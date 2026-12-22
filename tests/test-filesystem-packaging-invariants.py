#!/usr/bin/env python3
"""Regression guards for filesystem safety, D-Bus authorization and hardware IDs."""
from pathlib import Path
import sys

root = Path(sys.argv[1])
source = (root / "src/rcl-hostname.c").read_text(encoding="utf-8")
hardware_source = (root / "src/rcl-hardware.c").read_text(encoding="utf-8")
properties_source = (root / "src/rcl-hostname-properties.c").read_text(encoding="utf-8")
hardware_methods_source = (root / "src/rcl-hostname-hardware.c").read_text(encoding="utf-8")
polkit_source = (root / "src/rcl-polkit.c").read_text(encoding="utf-8")
main_source = (root / "src/main.c").read_text(encoding="utf-8")
meson = (root / "data/meson.build").read_text(encoding="utf-8")
top_meson = (root / "meson.build").read_text(encoding="utf-8")
slackbuild = (root / "hostnamed.SlackBuild").read_text(encoding="utf-8")
hostnamectl = (root / "slack/hostnamectl").read_text(encoding="utf-8")
rules = (root / "data/org.freedesktop.hostname1.rules.in").read_text(encoding="utf-8")


def require(condition, message):
    if not condition:
        raise AssertionError(message)


# D-Bus setters authorize the actual system-bus caller before privileged work.
for fragment, message in [
    ("polkit_system_bus_name_new", "authorization must bind to the D-Bus caller"),
    ("polkit_authority_check_authorization (", "mutating calls must go through PolicyKit"),
    ("POLKIT_CHECK_AUTHORIZATION_FLAGS_ALLOW_USER_INTERACTION", "interactive calls must permit a polkit agent"),
    ('"org.freedesktop.DBus.Error.AccessDenied"', "denials must return AccessDenied"),
    ('"org.freedesktop.DBus.Error.InteractiveAuthorizationRequired"', "challenges must request interactive authorization"),
    ('"org.freedesktop.DBus.Error.Failed"', "authorization failures must be reported"),
]:
    require(fragment in polkit_source, message)
require("rcl_polkit_check_async" in source, "daemon must delegate authorization to the Polkit module")
require("@PRIVILEGED_GROUP@" in rules and "subject.isInGroup" in rules,
        "polkit rules must grant configured privileged-group users access")
require("org.freedesktop.hostname1.set-static-hostname" in rules and
        "org.freedesktop.hostname1.set-machine-info" in rules,
        "polkit rules must cover hostname and machine-info mutations")
require("org.freedesktop.hostname1.get-description" in rules,
        "polkit rules must include the protected system description action")
require("org.freedesktop.hostname1.get-description" in
        (root / "data/org.freedesktop.hostname1.policy").read_text(encoding="utf-8"),
        "get-description must have a declared Polkit policy action")

# UUID validation enforces the canonical 8-4-4-4-12 form and rejects
# all-zero/all-FF placeholders. Unsupported hardware reads return a stable
# D-Bus NotSupported error.
uuid_start = hardware_methods_source.index("parse_uuid_bytes(")
uuid_end = hardware_methods_source.index("static void\nrcl_hostname_do_get_product_uuid", uuid_start)
uuid_fn = hardware_methods_source[uuid_start:uuid_end]
for fragment, message in [
    ("input_len != 36", "UUID must have canonical length"),
    ("const gchar *original = str", "UUID validation must retain the original input pointer"),
    ("original[i] == '-'", "UUID hyphen checks must use the original input"),
    ("i == 8 || i == 13 || i == 18 || i == 23", "UUID hyphens must be in canonical positions"),
    ("or_all != 0 && and_all != 0xff", "empty UUID placeholders must be rejected"),
]:
    require(fragment in uuid_fn, message)
require('"org.freedesktop.DBus.Error.NotSupported"' in hardware_methods_source,
        "unavailable product UUID must return NotSupported")

# Hardware identification should ignore DMI placeholders and fall back to
# board/device-tree data where available.
for fragment, message in [
    ("rcl_dmi_is_placeholder", "firmware placeholders must be filtered"),
    ("RCL_DMI_BOARD_VENDOR", "board vendor must be considered"),
    ("RCL_DMI_BOARD_NAME", "board model must be considered"),
    ("rcl_hardware_first_usable_dup (a, b, NULL)", "HardwareVendor must use DMI vendor fields"),
    ("rcl_hardware_first_usable_dup (a, b, dt)", "hardware model must fall back to device-tree model"),
    ("rcl_hardware_read_dt_string (RCL_DT_MODEL)", "hardware model must read device-tree model"),
    ("rcl_hardware_is_container", "DMI discovery must be suppressible in containers"),
    ("hardware_string_is_safe", "firmware strings must be UTF-8 and control-character safe"),
    ("tm.tm_mday != (int) values[1]", "firmware dates must reject normalized invalid calendar dates"),
    ('"System Product Name"', "common DMI placeholders must be recognized"),
]:
    require(fragment in hardware_source, message)
require("RCL_DT_SERIAL" in hardware_methods_source, "hardware serial must fall back to device-tree serial")
require("rcl_hardware_snapshot_new" in hardware_source and
        "if (refresh_hardware &&" in properties_source,
        "hardware discovery must be gated and use snapshots")
require("FS_IOC_GETFSUUID" in properties_source and '"FileSystemID"' in properties_source,
        "FileSystemID must use the /var filesystem UUID ioctl")
require('property name="FileSystemID" type="ay"' in
        (root / "data/org.freedesktop.hostname1.xml").read_text(encoding="utf-8"),
        "FileSystemID must be present in the public D-Bus XML")
require("g_strcmp0 (s->sku, s->model) == 0" in hardware_source and
        "g_strcmp0 (s->version, s->sku) == 0" in hardware_source,
        "duplicate SKU/version values must be suppressed")
require("parse_id128_string" in properties_source,
        "machine-id and boot-id must be parsed as strict 128-bit identifiers")
require("IOCTL_VM_SOCKETS_GET_LOCAL_CID" in properties_source and '"/dev/vsock"' in properties_source,
        "VSockCID must be queried through the vsock ioctl, not the device-node dev number")
dbus_introspection = (root / "src/rcl-dbus.c").read_text(encoding="utf-8")
for prop in ("DefaultHostname", "OperatingSystemPrettyName",
             "OperatingSystemFancyName", "OperatingSystemCPEName",
             "OperatingSystemSupportEnd", "HomeURL",
             "OperatingSystemImageID", "OperatingSystemImageVersion"):
    require(f"name='{prop}'" in dbus_introspection and
            "value='true'" in dbus_introspection[
                dbus_introspection.index(f"name='{prop}'"):
                dbus_introspection.index("</property>",
                    dbus_introspection.index(f"name='{prop}'"))],
            f"{prop} must advertise live PropertiesChanged notifications")

# hostnamectl is installed by both supported packaging paths and uses D-Bus
# instead of writing /etc/machine-info itself.
for fragment, message in [
    ("org.freedesktop.hostname1.service", "D-Bus activation service must be installed"),
    ("org.freedesktop.hostname1.conf", "system bus policy must be installed"),
    ("org.freedesktop.hostname1.xml", "D-Bus interface metadata must be installed"),
    ("org.freedesktop.hostname1.policy", "polkit policy must be installed"),
    ("org.freedesktop.hostname1.rules", "polkit rules must be installed"),
]:
    require(fragment in meson, message)
require("install_data(\n  'slack/hostnamectl'" in top_meson,
        "Meson installs must include hostnamectl")
require("DESTDIR=$PKG $NINJA install" in slackbuild,
        "SlackBuild must install Meson-managed files into the package root")
require("cat slack/hostnamectl > $PKG/usr/bin/hostnamectl" not in slackbuild,
        "SlackBuild must not duplicate Meson's hostnamectl installation")
require("gdbus call --system" in hostnamectl and "dbus_set SetStaticHostname" in hostnamectl,
        "hostnamectl must use the system D-Bus API")
require("/etc/machine-info" not in hostnamectl and "MACHINE_INFO_FILE" not in hostnamectl,
        "hostnamectl must not bypass the daemon for machine-info writes")

print("filesystem, authorization and hardware invariants: PASS")
