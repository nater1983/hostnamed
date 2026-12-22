#!/usr/bin/env python3
"""Verify hostname1's embedded and installed D-Bus contracts stay compatible."""
import ast
from pathlib import Path
import re
import sys
import xml.etree.ElementTree as ET

dbus_source = Path(sys.argv[1]).read_text(encoding="utf-8")
installed_xml = Path(sys.argv[2]).read_text(encoding="utf-8")

match = re.search(
    r"static const gchar hostname1_introspection_xml\[\]\s*=\s*(.*?);",
    dbus_source,
    re.DOTALL,
)
if not match:
    raise AssertionError("embedded hostname1 introspection XML was not found")

literals = re.findall(r'"(?:\\.|[^"\\])*"', match.group(1))
if not literals:
    raise AssertionError("embedded hostname1 XML has no C string literals")
embedded_xml = "".join(ast.literal_eval(literal) for literal in literals)


def contract(xml_text):
    root = ET.fromstring(xml_text)
    interface = root.find("./interface[@name='org.freedesktop.hostname1']")
    if interface is None:
        raise AssertionError("org.freedesktop.hostname1 interface is missing")

    methods = {}
    for method in interface.findall("method"):
        methods[method.attrib["name"]] = tuple(
            (arg.attrib.get("direction", "in"), arg.attrib["type"])
            for arg in method.findall("arg")
        )

    properties = {
        prop.attrib["name"]: (prop.attrib["type"], prop.attrib["access"])
        for prop in interface.findall("property")
    }
    return methods, properties


expected_methods = {
    "SetHostname": (("in", "s"), ("in", "b")),
    "SetStaticHostname": (("in", "s"), ("in", "b")),
    "SetPrettyHostname": (("in", "s"), ("in", "b")),
    "SetIconName": (("in", "s"), ("in", "b")),
    "SetChassis": (("in", "s"), ("in", "b")),
    "SetDeployment": (("in", "s"), ("in", "b")),
    "SetLocation": (("in", "s"), ("in", "b")),
    "SetTags": (("in", "as"),),
    "AddAndRemoveTags": (("in", "as"), ("in", "as")),
    "GetProductUUID": (("in", "b"), ("out", "ay")),
    "GetHardwareSerial": (("out", "s"),),
    "Describe": (("out", "s"),),
    "GetMachineInfo": (("in", "s"), ("out", "s")),
}

expected_properties = {
    "Hostname": ("s", "read"),
    "StaticHostname": ("s", "read"),
    "PrettyHostname": ("s", "read"),
    "DefaultHostname": ("s", "read"),
    "HostnameSource": ("s", "read"),
    "IconName": ("s", "read"),
    "Chassis": ("s", "read"),
    "Deployment": ("s", "read"),
    "Location": ("s", "read"),
    "Tags": ("as", "read"),
    "KernelName": ("s", "read"),
    "KernelRelease": ("s", "read"),
    "KernelVersion": ("s", "read"),
    "OperatingSystemPrettyName": ("s", "read"),
    "OperatingSystemFancyName": ("s", "read"),
    "OperatingSystemCPEName": ("s", "read"),
    "OperatingSystemSupportEnd": ("t", "read"),
    "HomeURL": ("s", "read"),
    "OperatingSystemImageID": ("s", "read"),
    "OperatingSystemImageVersion": ("s", "read"),
    "HardwareVendor": ("s", "read"),
    "HardwareModel": ("s", "read"),
    "HardwareSKU": ("s", "read"),
    "HardwareVersion": ("s", "read"),
    "FirmwareVersion": ("s", "read"),
    "FirmwareVendor": ("s", "read"),
    "FirmwareDate": ("t", "read"),
    "MachineID": ("ay", "read"),
    "BootID": ("ay", "read"),
    "FileSystemID": ("ay", "read"),
    "VSockCID": ("u", "read"),
    "ChassisAssetTag": ("s", "read"),
}

embedded = contract(embedded_xml)
installed = contract(installed_xml)

if embedded != installed:
    raise AssertionError("embedded and installed hostname1 XML contracts differ")
if embedded[0] != expected_methods:
    raise AssertionError(f"hostname1 method signatures differ from expected contract: {embedded[0]}")
if embedded[1] != expected_properties:
    raise AssertionError(f"hostname1 property names/types differ from expected contract: {embedded[1]}")

print("hostname1 D-Bus contract: PASS")
