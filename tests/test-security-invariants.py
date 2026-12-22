#!/usr/bin/env python3
"""Source-level security regression guards for hostnamed's privileged paths."""
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text(encoding="utf-8")
config_source = (Path(sys.argv[1]).parent / "rcl-config.c").read_text(encoding="utf-8")
dbus_source = (Path(sys.argv[1]).parent / "rcl-dbus.c").read_text(encoding="utf-8")
tags_source = (Path(sys.argv[1]).parent / "rcl-hostname-tags.c").read_text(encoding="utf-8")
machine_info_source = (Path(sys.argv[1]).parent / "rcl-hostname-machine-info.c").read_text(encoding="utf-8")
hostnamectl = Path(sys.argv[2]).read_text(encoding="utf-8")
interface_xml = Path(sys.argv[3]).read_text(encoding="utf-8")


def require(condition, message):
    if not condition:
        raise AssertionError(message)


# Atomic privileged writes: root ownership, no symlink traversal, safe mode,
# explicit 0644 for machine-info, complete writes and durability reporting.
atomic_start = config_source.index("atomic_replace_file_mode (const gchar *path")
atomic_end = config_source.index("/* Preserve the historical call shape", atomic_start)
atomic = config_source[atomic_start:atomic_end]
for fragment, message in [
    ("g_lstat (path, &st)", "replacement must lstat the destination"),
    ("!S_ISREG (st.st_mode)", "replacement must reject non-regular destinations"),
    ("fchown (fd, 0, 0)", "replacement must normalize ownership to root"),
    ("required_mode != 0", "replacement must support an explicit required mode"),
    ("safe_mode &= ~0022;", "replacement must strip group/world write permissions"),
    ("fchmod (fd, safe_mode)", "replacement must apply the safe mode"),
    ("fsync (fd)", "temporary file contents must be synced before rename"),
    ("g_rename (tmp_path, path)", "replacement must use atomic rename"),
    ("sync_parent_directory (path, error)", "directory sync errors must propagate"),
]:
    require(fragment in atomic, message)

# Machine-info writes are serialized and always enforce 0644. Lock creation
# rejects symlinks and untrusted owners; unrelated keys survive updates.
lock_start = config_source.index("lock_machine_info_file (GError **error)")
lock_end = config_source.index("gboolean\nwrite_machine_info_key", lock_start)
lock_fn = config_source[lock_start:lock_end]
for fragment, message in [
    ("O_NOFOLLOW", "machine-info lock must not follow symlinks"),
    ("flock (fd, LOCK_EX)", "machine-info writes must be serialized"),
    ("st.st_uid != 0", "machine-info lock must be root-owned"),
    ("S_ISREG (st.st_mode)", "machine-info lock must be a regular file"),
]:
    require(fragment in lock_fn, message)

writer_start = config_source.index("gboolean\nwrite_machine_info_key")
writer_end = config_source.index("static gboolean\nrcl_machine_info_value_is_safe", writer_start)
writer = config_source[writer_start:writer_end]
require(writer.index("lock_machine_info_file (error)") <
        writer.index("g_file_get_contents (RCL_MACHINE_INFO_FILE"),
        "machine-info must be locked before reading")
require("atomic_replace_file_mode (RCL_MACHINE_INFO_FILE, out->str," in writer and
        "out->len, 0644, error)" in writer,
        "machine-info replacement must explicitly request mode 0644")
require("Preserve comments, malformed lines, and unrelated entries" in writer,
        "machine-info updates must preserve unrelated entries")

# Static hostname changes must not write PRETTY_HOSTNAME. The CLI must use
# hostname1 D-Bus calls, leaving privileged file writes to the daemon.
static_start = source.index("do_set_static_hostname (")
static_end = source.index("/* Execute the requested operation only after Polkit authorizes it. */", static_start)
static_fn = source[static_start:static_end]
require("write_machine_info_key" not in static_fn and "PRETTY_HOSTNAME" not in static_fn,
        "static hostname changes must not overwrite PRETTY_HOSTNAME")
for method in ("SetStaticHostname", "SetHostname", "SetPrettyHostname",
               "SetIconName", "SetChassis", "SetDeployment", "SetLocation"):
    require("dbus_set " + method in hostnamectl,
            f"hostnamectl must route {method} through D-Bus")
require("/etc/machine-info" not in hostnamectl and
        "MACHINE_INFO_FILE" not in hostnamectl and "mv " not in hostnamectl,
        "hostnamectl must not write privileged configuration files directly")

# Machine-info updates remain isolated from authorization dispatch. The operation
# validates values, sanitizes the FQDN-style pretty hostname, writes through
# the shared atomic machine-info writer, and refreshes exported properties.
require("rcl_derive_pretty_hostname" in machine_info_source and
        "rcl_machine_info_value_is_safe" in machine_info_source,
        "machine-info module must retain pretty-hostname and value validation")
require("write_machine_info_key( key, name, &error )" in machine_info_source and
        "rcl_daemon_sync_dbus_properties( daemon )" in machine_info_source,
        "machine-info operation must persist and refresh exported properties")
require("rcl_hostname_do_set_machine_info (ctx->daemon" in source,
        "authorized machine-info requests must dispatch to the dedicated module")

# Machine-info access is restricted to valid field names; unknown/missing
# fields are rejected instead of exposing arbitrary files.
get_start = source.index("method == RCL_METHOD_GET_MACHINE_INFO")
get_end = source.index("method == RCL_METHOD_DESCRIBE", get_start)
get_handler = source[get_start:get_end]
require('"^[A-Z][A-Z0-9_]*$"' in get_handler and
        "g_regex_match_simple" in get_handler,
        "machine-info field names must be validated")
require("Machine-info field" in get_handler and "not set" in get_handler,
        "missing machine-info fields must be reported")

# Keep these methods on the upstream hostname1 signatures. They do not
# expose an interactive argument; the daemon requests interactive Polkit
# authorization by default for these operations.
for method in ("GetHardwareSerial", "SetTags", "AddAndRemoveTags"):
    method_start = dbus_source.index(f"<method name='{method}'>")
    method_end = dbus_source.index("</method>", method_start)
    embedded_method = dbus_source[method_start:method_end]
    require("arg name='interactive'" not in embedded_method,
            f"{method} must not expose a non-upstream interactive argument")
    xml_start = interface_xml.index(f'<method name="{method}">')
    xml_end = interface_xml.index("</method>", xml_start)
    xml_method = interface_xml[xml_start:xml_end]
    require('name="interactive"' not in xml_method,
            f"{method} must use the upstream D-Bus signature")

require("gboolean interactive = TRUE;" in source,
        "methods without an interactive argument must permit Polkit prompting")
require("check_polkit_async(ctx, RCL_HOSTNAME_POLKIT_GET_HARDWARE_SERIAL, interactive)" in source,
        "GetHardwareSerial must still use Polkit authorization")
require("check_polkit_async(ctx,RCL_HOSTNAME_POLKIT_SET_MACHINE_INFO,interactive)" in source,
        "tag updates must still use Polkit authorization")
require('g_variant_get(parameters,"(@as)",&addv)' in tags_source and
        'g_variant_get(parameters,"(@as@as)",&addv,&removev)' in tags_source,
        "tag handlers must parse upstream argument signatures")
require("RCL_HOSTNAME_POLKIT_GET_DESCRIPTION" in source and
        "check_polkit_async (ctx, RCL_HOSTNAME_POLKIT_GET_DESCRIPTION, TRUE)" in source,
        "Describe must be authorized through the get-description Polkit action")
require("case OP_DESCRIBE:" in source and "do_describe (ctx->daemon, ctx->invocation)" in source,
        "Describe must execute only after successful authorization")

print("security source invariants: PASS")
