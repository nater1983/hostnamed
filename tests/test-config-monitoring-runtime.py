#!/usr/bin/env python3
"""Runtime configuration monitoring on a private D-Bus instance.

This test deliberately edits the three compile-time configuration files. It
therefore refuses to run unless all paths are existing regular files beneath
one shared directory in /tmp. Original bytes and modes are restored in finally.
"""
import os
import pathlib
import select
import shutil
import subprocess
import sys
import tempfile
import time

SERVICE = "org.freedesktop.hostname1"
OBJECT = "/org/freedesktop/hostname1"
TIMEOUT = 12.0


def fail(message):
    raise AssertionError(message)


def require_safe_paths(paths):
    resolved = []
    for raw in paths:
        path = pathlib.Path(raw)
        if not path.is_absolute() or path.is_symlink() or not path.is_file():
            fail("refusing to modify non-regular, missing, symlink, or relative config path: " + raw)
        real = path.resolve(strict=True)
        if os.path.commonpath((str(real), "/tmp")) != "/tmp":
            fail("refusing to modify config path outside /tmp: " + str(real))
        resolved.append(real)
    parents = {p.parent for p in resolved}
    if len(parents) != 1:
        fail("all three test config files must share one parent directory")
    return resolved


def wait_until(check, label, timeout=TIMEOUT):
    deadline = time.monotonic() + timeout
    last = None
    while time.monotonic() < deadline:
        try:
            value = check()
            if value:
                return value
        except (OSError, subprocess.SubprocessError) as exc:
            last = str(exc)
        time.sleep(0.15)
    fail("timed out waiting for " + label + (": " + last if last else ""))


def get_property(env, name):
    result = subprocess.run(
        ["gdbus", "call", "--system", "--dest", SERVICE,
         "--object-path", OBJECT, "--method",
         "org.freedesktop.DBus.Properties.Get", SERVICE, name],
        env=env, capture_output=True, text=True, timeout=4, check=False,
    )
    if result.returncode != 0:
        return None
    return result.stdout.strip()


def property_equals(env, name, value):
    result = get_property(env, name)
    return result if result and ("'" + value + "'") in result else None


def call_method(env, method, *arguments):
    return subprocess.run(
        ["gdbus", "call", "--system", "--dest", SERVICE,
         "--object-path", OBJECT, "--method", SERVICE + "." + method,
         *arguments],
        env=env, capture_output=True, text=True, timeout=4, check=False,
    )


def introspect_xml(env):
    return subprocess.run(
        ["gdbus", "introspect", "--system", "--dest", SERVICE,
         "--object-path", OBJECT, "--xml"],
        env=env, capture_output=True, text=True, timeout=4, check=False,
    )


def set_property(env, name, value):
    # dbus-send bypasses gdbus client-side validation. The D-Bus server still
    # enforces the introspected read-only access flag before calling set_property.
    return subprocess.run(
        ["dbus-send", "--system", "--print-reply", "--dest=" + SERVICE,
         OBJECT, "org.freedesktop.DBus.Properties.Set",
         "string:" + SERVICE, "string:" + name, "variant:string:" + value],
        env=env, capture_output=True, text=True, timeout=4, check=False,
    )


def atomic_write(path, content):
    fd, temporary = tempfile.mkstemp(prefix=".hostnamed-test-", dir=str(path.parent))
    try:
        with os.fdopen(fd, "wb") as stream:
            stream.write(content)
            stream.flush()
            os.fsync(stream.fileno())
        os.chmod(temporary, path.stat().st_mode & 0o777)
        os.replace(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)


def wait_signal(monitor, property_name, timeout=TIMEOUT):
    deadline = time.monotonic() + timeout
    captured = ""
    while time.monotonic() < deadline:
        remaining = max(0, deadline - time.monotonic())
        ready, _, _ = select.select([monitor.stdout.fileno()], [], [], min(0.25, remaining))
        if not ready:
            if monitor.poll() is not None:
                fail("gdbus monitor exited unexpectedly")
            continue
        chunk = os.read(monitor.stdout.fileno(), 4096).decode("utf-8", errors="replace")
        captured += chunk
        if "PropertiesChanged" in captured and property_name in captured:
            return
    fail("no PropertiesChanged signal observed for " + property_name + "; monitor output: " + captured[-2000:])


def stop_process(process):
    if process is not None and process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=5)


def main():
    if len(sys.argv) != 5:
        print("usage: test-config-monitoring-runtime.py HOSTNAMED HOSTNAME_FILE MACHINE_INFO_FILE OS_RELEASE_FILE", file=sys.stderr)
        return 2
    for tool in ("dbus-daemon", "gdbus", "dbus-send"):
        if shutil.which(tool) is None:
            print("SKIP: missing " + tool)
            return 77

    executable = pathlib.Path(sys.argv[1]).resolve()
    if not executable.is_file():
        print("missing hostnamed executable: " + str(executable), file=sys.stderr)
        return 2

    try:
        hostname_path, machine_path, os_path = require_safe_paths(sys.argv[2:])
    except AssertionError as exc:
        print("SKIP: " + str(exc), file=sys.stderr)
        return 77

    originals = {
        path: (path.read_bytes(), path.stat().st_mode & 0o777)
        for path in (hostname_path, machine_path, os_path)
    }

    daemon = bus = monitor = None
    try:
        hostname_path.write_text("runtime-before.example.test\n", encoding="utf-8")
        machine_path.write_text(
            'PRETTY_HOSTNAME="Runtime Before"\nDEPLOYMENT="Test"\n',
            encoding="utf-8",
        )
        os_path.write_text(
            'NAME="Hostnamed Test"\nPRETTY_NAME="Hostnamed Runtime Before"\n'
            'DEFAULT_HOSTNAME="runtime-default-before.example.test"\n',
            encoding="utf-8",
        )

        with tempfile.TemporaryDirectory(prefix="hostnamed-config-bus-") as tmp:
            directory = pathlib.Path(tmp)
            socket = directory / "bus"
            config = directory / "system.conf"
            log_path = directory / "hostnamed.log"
            config.write_text(
                '<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN" '
                '"http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">\n'
                '<busconfig>\n'
                '  <type>system</type>\n'
                '  <listen>unix:path=' + str(socket) + '</listen>\n'
                '  <policy context="default">\n'
                '    <allow send_destination="*"/>\n'
                '    <allow receive_sender="*"/>\n'
                '    <allow own="*"/>\n'
                '  </policy>\n'
                '</busconfig>\n',
                encoding="utf-8",
            )
            env = os.environ.copy()
            env["DBUS_SYSTEM_BUS_ADDRESS"] = "unix:path=" + str(socket)
            env.pop("G_DEBUG", None)

            with log_path.open("w+", encoding="utf-8") as log:
                bus = subprocess.Popen(
                    ["dbus-daemon", "--config-file=" + str(config),
                     "--nofork", "--nopidfile"],
                    stdout=subprocess.DEVNULL, stderr=log,
                )
                wait_until(lambda: socket.exists() and bus.poll() is None,
                           "private D-Bus socket")
                daemon = subprocess.Popen(
                    [str(executable), "--verbose"], env=env,
                    stdout=log, stderr=subprocess.STDOUT,
                )

                wait_until(lambda: property_equals(env, "StaticHostname",
                                                   "runtime-before.example.test"),
                           "initial StaticHostname")
                wait_until(lambda: property_equals(env, "PrettyHostname",
                                                   "Runtime Before"),
                           "initial PrettyHostname")
                wait_until(lambda: property_equals(env, "OperatingSystemPrettyName",
                                                   "Hostnamed Runtime Before"),
                           "initial OperatingSystemPrettyName")
                wait_until(lambda: property_equals(env, "DefaultHostname",
                                                   "runtime-default-before.example.test"),
                           "initial DefaultHostname")
                print("PASS: initial hostname, machine-info, and os-release properties")

                readonly_write = set_property(env, "StaticHostname", "should-not-be-written.example.test")
                if (readonly_write.returncode == 0 or
                        "Error org.freedesktop.DBus.Error.InvalidArgs:" not in readonly_write.stderr or
                        "is not writable" not in readonly_write.stderr):
                    fail("D-Bus did not reject the read-only StaticHostname write as expected: " +
                         readonly_write.stderr.strip())
                if not property_equals(env, "StaticHostname", "runtime-before.example.test"):
                    fail("StaticHostname changed after rejected read-only property write")
                print("PASS: read-only hostname properties reject D-Bus writes without changing state")

                introspection = introspect_xml(env)
                if introspection.returncode != 0:
                    fail("D-Bus introspection failed: " + introspection.stderr.strip())
                try:
                    import xml.etree.ElementTree as ET
                    root = ET.fromstring(introspection.stdout)
                    source_xml = ET.parse(
                        pathlib.Path(__file__).resolve().parents[1] /
                        "data" / "org.freedesktop.hostname1.xml"
                    ).getroot()
                except (ET.ParseError, OSError) as exc:
                    fail("could not parse runtime or canonical D-Bus introspection XML: " + str(exc))
                interface = root.find("./interface[@name='" + SERVICE + "']")
                source_interface = source_xml.find("./interface[@name='" + SERVICE + "']")
                if interface is None or source_interface is None:
                    fail("hostname1 interface missing from runtime or canonical introspection")

                def annotations(node):
                    return sorted(
                        (item.get("name"), item.get("value"))
                        for item in node.findall("./annotation")
                    )

                def method_signatures(node):
                    signatures = {}
                    for method in node.findall("./method"):
                        signatures[method.get("name")] = (
                            tuple((arg.get("type"), arg.get("direction", "in"))
                                  for arg in method.findall("./arg")),
                            tuple(annotations(method)),
                        )
                    return signatures

                runtime_methods = method_signatures(interface)
                source_methods = method_signatures(source_interface)
                if runtime_methods != source_methods:
                    fail("runtime/canonical method introspection differs; runtime=" +
                         repr(runtime_methods) + " canonical=" + repr(source_methods))

                def property_signatures(node):
                    return {
                        prop.get("name"): (
                            prop.get("type"), prop.get("access"), tuple(annotations(prop))
                        )
                        for prop in node.findall("./property")
                    }

                runtime_properties = property_signatures(interface)
                source_properties = property_signatures(source_interface)
                if runtime_properties != source_properties:
                    fail("runtime/canonical property introspection differs; runtime=" +
                         repr(runtime_properties) + " canonical=" + repr(source_properties))

                def signal_signatures(node):
                    return {
                        signal.get("name"): tuple(
                            (arg.get("type"), arg.get("direction", "out"))
                            for arg in signal.findall("./arg")
                        )
                        for signal in node.findall("./signal")
                    }

                runtime_signals = signal_signatures(interface)
                source_signals = signal_signatures(source_interface)
                if runtime_signals != source_signals:
                    fail("runtime/canonical signal introspection differs; runtime=" +
                         repr(runtime_signals) + " canonical=" + repr(source_signals))
                print("PASS: runtime D-Bus methods, properties, annotations, and signals match canonical interface XML")

                method_node = interface.find("./method[@name='GetMachineInfo']") if interface is not None else None
                args = method_node.findall("./arg") if method_node is not None else []
                signature = [(arg.get("type"), arg.get("direction", "in")) for arg in args]
                if signature != [("s", "in"), ("s", "out")]:
                    fail("GetMachineInfo introspection signature mismatch: " + repr(signature))
                print("PASS: D-Bus introspection exports GetMachineInfo with signature (s) -> (s)")

                machine_info = call_method(env, "GetMachineInfo", "PRETTY_HOSTNAME")
                if machine_info.returncode != 0 or "'Runtime Before'" not in machine_info.stdout:
                    fail("GetMachineInfo did not return PRETTY_HOSTNAME: " +
                         machine_info.stderr.strip())
                print("PASS: GetMachineInfo returns configured machine-info values")

                invalid_field = call_method(env, "GetMachineInfo", "pretty_hostname")
                if (invalid_field.returncode == 0 or
                        "GDBus.Error:org.freedesktop.DBus.Error.InvalidArgs:" not in invalid_field.stderr or
                        "Invalid machine-info field name" not in invalid_field.stderr):
                    fail("GetMachineInfo did not return the expected InvalidArgs error: " +
                         invalid_field.stderr.strip())
                print("PASS: GetMachineInfo rejects invalid field names")

                missing_field = call_method(env, "GetMachineInfo", "ICON_NAME")
                if (missing_field.returncode == 0 or
                        "GDBus.Error:org.freedesktop.DBus.Error.InvalidArgs:" not in missing_field.stderr or
                        "is not set" not in missing_field.stderr):
                    fail("GetMachineInfo did not return the expected unset-field InvalidArgs error: " +
                         missing_field.stderr.strip())
                print("PASS: GetMachineInfo reports unset fields")

                monitor = subprocess.Popen(
                    ["gdbus", "monitor", "--system", "--dest", SERVICE],
                    env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                    text=True, bufsize=1,
                )
                time.sleep(0.3)

                atomic_write(hostname_path, b"runtime-after.example.test\n")
                wait_until(lambda: property_equals(env, "StaticHostname",
                                                   "runtime-after.example.test"),
                           "StaticHostname update")
                wait_signal(monitor, "StaticHostname")
                print("PASS: HOSTNAME atomic replacement updates StaticHostname and emits PropertiesChanged")

                atomic_write(
                    machine_path,
                    b'PRETTY_HOSTNAME="Runtime After"\nDEPLOYMENT="Test Updated"\n',
                )
                wait_until(lambda: property_equals(env, "PrettyHostname",
                                                   "Runtime After"),
                           "PrettyHostname update")
                wait_signal(monitor, "PrettyHostname")
                updated_machine_info = call_method(env, "GetMachineInfo", "PRETTY_HOSTNAME")
                if updated_machine_info.returncode != 0 or "'Runtime After'" not in updated_machine_info.stdout:
                    fail("GetMachineInfo did not return the updated PRETTY_HOSTNAME: " +
                         updated_machine_info.stderr.strip())
                print("PASS: machine-info atomic replacement updates PrettyHostname, GetMachineInfo, and PropertiesChanged")

                atomic_write(
                    os_path,
                    b'NAME="Hostnamed Test"\nPRETTY_NAME="Hostnamed Runtime After"\n'
                    b'DEFAULT_HOSTNAME="runtime-default-after.example.test"\n',
                )
                wait_until(lambda: property_equals(env, "OperatingSystemPrettyName",
                                                   "Hostnamed Runtime After"),
                           "OperatingSystemPrettyName update")
                wait_until(lambda: property_equals(env, "DefaultHostname",
                                                   "runtime-default-after.example.test"),
                           "DefaultHostname update")
                wait_signal(monitor, "OperatingSystemPrettyName")
                print("PASS: os-release atomic replacement updates OS properties and emits PropertiesChanged")

                if daemon.poll() is not None:
                    fail("hostnamed exited during configuration monitoring test")
                print("PASS: hostnamed remained running on the private bus")
        return 0
    except Exception as exc:
        print("FAIL: " + str(exc), file=sys.stderr)
        return 1
    finally:
        stop_process(monitor)
        stop_process(daemon)
        stop_process(bus)
        for path, (content, mode) in originals.items():
            try:
                atomic_write(path, content)
                os.chmod(path, mode)
            except OSError as exc:
                print("ERROR: could not restore " + str(path) + ": " + str(exc),
                      file=sys.stderr)


if __name__ == "__main__":
    sys.exit(main())
