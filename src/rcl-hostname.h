/*
 * Copyright (C) 2026 Nathaniel Russell <naterussell83@gmail.com>
 *
 * Licensed under the GNU General Public License Version 2
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

#pragma once

#include <gio/gio.h>
#include <glib.h>
#include <glib-object.h>

G_BEGIN_DECLS

/*---------------------------------------------------------------------------
  RclDaemon – abstract base type shared with main.c
  (Mirrors the pattern used in rcl-timedate.h so main.c stays consistent.)
 ---------------------------------------------------------------------------*/

#define RCL_TYPE_DAEMON       (rcl_daemon_get_type())
#define RCL_DAEMON(o)         (G_TYPE_CHECK_INSTANCE_CAST ((o), RCL_TYPE_DAEMON, RclDaemon))
#define RCL_IS_DAEMON(o)      (G_TYPE_CHECK_INSTANCE_TYPE ((o), RCL_TYPE_DAEMON))

typedef struct _RclDaemon      RclDaemon;
typedef struct _RclDaemonClass RclDaemonClass;

struct _RclDaemon
{
  GObject parent_instance;
};

struct _RclDaemonClass
{
  GObjectClass parent_class;
};

GType      rcl_daemon_get_type   ( void ) G_GNUC_CONST;
RclDaemon *rcl_daemon_new        ( void );
gboolean   rcl_daemon_startup    ( RclDaemon *daemon, GDBusConnection *connection );
void       rcl_daemon_shutdown   ( RclDaemon *daemon );
void       rcl_daemon_set_debug  ( RclDaemon *daemon, gboolean debug );

/*---------------------------------------------------------------------------
  RclHostnameDaemon – the concrete GObject that owns the D-Bus skeleton for
  org.freedesktop.hostname1.

  Properties exposed on the bus (all read-only for clients; written via the
  Set* methods with polkit authorisation):

    Hostname          – transient hostname (sethostname(2))
    StaticHostname    – value stored in /etc/HOSTNAME
    PrettyHostname    – human-readable name from /etc/machine-info
    DefaultHostname   – compiled-in or distro default (read-only)
    HostnameSource    – one of: "static", "transient", "default"  (string)
    IconName          – e.g. "computer-laptop" from /etc/machine-info or chassis
    Chassis           – "desktop", "laptop", "server", "tablet", "handset", …
    Deployment        – e.g. "production" from /etc/machine-info
    Location          – freeform location string from /etc/machine-info
    KernelName        – uname.sysname  (e.g. "Linux")
    KernelRelease     – uname.release  (e.g. "6.6.0")
    KernelVersion     – uname.version
    OperatingSystemPrettyName   – from /etc/os-release PRETTY_NAME
    OperatingSystemCPEName      – from /etc/os-release CPE_NAME (may be empty)
    OperatingSystemHomeURL      – from /etc/os-release HOME_URL  (may be empty)
    HardwareVendor    – from DMI or device-tree (may be empty)
    HardwareModel     – from DMI or device-tree (may be empty)
    FirmwareVersion   – from DMI (may be empty)
    FirmwareDate      – from DMI (may be empty)
    FileSystemID      – UUID of the filesystem backing /var (may be zero)

  Methods:
    SetHostname       (s name, b interactive)  – sets transient hostname
    SetStaticHostname (s name, b interactive)  – writes /etc/HOSTNAME
    SetPrettyHostname (s name, b interactive)  – writes PRETTY_HOSTNAME to /etc/machine-info
    SetIconName       (s name, b interactive)  – writes ICON_NAME to /etc/machine-info
    SetChassis        (s name, b interactive)  – writes CHASSIS to /etc/machine-info
    SetDeployment     (s name, b interactive)  – writes DEPLOYMENT to /etc/machine-info
    SetLocation       (s name, b interactive)  – writes LOCATION to /etc/machine-info
    SetTags           (as tags)                 – replaces machine tags
    AddAndRemoveTags  (as add, as remove)       – updates machine tags
    GetProductUUID    (b interactive) → ay      – returns DMI product UUID as byte array
    GetHardwareSerial () → s                    – returns the first usable DMI serial (product, board, chassis)
    Describe          ()             → s        – returns JSON blob of all properties

  The 'interactive' boolean is present only on methods whose upstream
  hostname1 signatures define it. Methods without that argument request
  interactive Polkit authorization by default.
 ---------------------------------------------------------------------------*/

#define RCL_TYPE_HOSTNAME_DAEMON        (rcl_hostname_daemon_get_type())
#define RCL_HOSTNAME_DAEMON(o)          (G_TYPE_CHECK_INSTANCE_CAST  ((o), RCL_TYPE_HOSTNAME_DAEMON, RclHostnameDaemon))
#define RCL_HOSTNAME_DAEMON_CLASS(k)    (G_TYPE_CHECK_CLASS_CAST     ((k), RCL_TYPE_HOSTNAME_DAEMON, RclHostnameDaemonClass))
#define RCL_IS_HOSTNAME_DAEMON(o)       (G_TYPE_CHECK_INSTANCE_TYPE  ((o), RCL_TYPE_HOSTNAME_DAEMON))
#define RCL_IS_HOSTNAME_DAEMON_CLASS(k) (G_TYPE_CHECK_CLASS_TYPE     ((k), RCL_TYPE_HOSTNAME_DAEMON))
#define RCL_HOSTNAME_DAEMON_GET_CLASS(o)(G_TYPE_INSTANCE_GET_CLASS   ((o), RCL_TYPE_HOSTNAME_DAEMON, RclHostnameDaemonClass))

typedef struct _RclHostnameDaemon      RclHostnameDaemon;
typedef struct _RclHostnameDaemonClass RclHostnameDaemonClass;
typedef struct _RclHostnameDaemonPrivate RclHostnameDaemonPrivate;

struct _RclHostnameDaemon
{
  RclDaemon                 parent_instance;
  RclHostnameDaemonPrivate *priv;
};

struct _RclHostnameDaemonClass
{
  RclDaemonClass parent_class;
};

GType              rcl_hostname_daemon_get_type ( void ) G_GNUC_CONST;

/*
 * rcl_daemon_sync_dbus_properties:
 *
 * Performs a full property refresh. DMI and device-tree hardware discovery
 * is performed once per daemon object lifetime, on the first full refresh.
 *
 * rcl_daemon_sync_config_properties:
 *
 * Refreshes file-backed and runtime properties without repeating hardware
 * discovery. Used for configuration monitor events and periodic reconciliation.
 */
void rcl_daemon_sync_dbus_properties ( RclHostnameDaemon *daemon );
void rcl_daemon_sync_config_properties ( RclHostnameDaemon *daemon );

/*---------------------------------------------------------------------------
  Polkit action IDs used when authorising hostname1 method calls.
  Defined here so the daemon implementation and regression checks can
  reference the same strings.
 ---------------------------------------------------------------------------*/

#define RCL_HOSTNAME_POLKIT_SET_HOSTNAME   "org.freedesktop.hostname1.set-hostname"
#define RCL_HOSTNAME_POLKIT_SET_STATIC     "org.freedesktop.hostname1.set-static-hostname"
#define RCL_HOSTNAME_POLKIT_SET_MACHINE_INFO \
                                           "org.freedesktop.hostname1.set-machine-info"
#define RCL_HOSTNAME_POLKIT_GET_PRODUCT_UUID \
                                           "org.freedesktop.hostname1.get-product-uuid"
#define RCL_HOSTNAME_POLKIT_GET_HARDWARE_SERIAL \
                                           "org.freedesktop.hostname1.get-hardware-serial"
#define RCL_HOSTNAME_POLKIT_GET_DESCRIPTION \
                                           "org.freedesktop.hostname1.get-description"

G_END_DECLS

/* Resolved method identifiers passed from the D-Bus routing layer. */
typedef enum {
  RCL_METHOD_UNKNOWN = 0,
  RCL_METHOD_SET_HOSTNAME, /* SetHostname */
  RCL_METHOD_SET_STATIC_HOSTNAME, /* SetStaticHostname */
  RCL_METHOD_SET_PRETTY_HOSTNAME, /* SetPrettyHostname */
  RCL_METHOD_SET_ICON_NAME, /* SetIconName */
  RCL_METHOD_SET_CHASSIS, /* SetChassis */
  RCL_METHOD_SET_DEPLOYMENT, /* SetDeployment */
  RCL_METHOD_SET_LOCATION, /* SetLocation */
  RCL_METHOD_GET_HARDWARE_SERIAL, /* GetHardwareSerial */
  RCL_METHOD_GET_PRODUCT_UUID, /* GetProductUUID */
  RCL_METHOD_SET_TAGS, /* SetTags */
  RCL_METHOD_ADD_AND_REMOVE_TAGS, /* AddAndRemoveTags */
  RCL_METHOD_GET_MACHINE_INFO, /* GetMachineInfo */
  RCL_METHOD_DESCRIBE, /* Describe */
} RclHostnameMethod;

/* Internal hostname operations invoked by the D-Bus adapter. */
GVariant *rcl_hostname_get_property_value (const gchar *property_name,
                                           GError **error, gpointer daemon);
void rcl_hostname_dispatch_method (GDBusConnection *connection,
  const gchar *sender, const gchar *object_path, const gchar *interface_name,
  RclHostnameMethod method, GVariant *parameters,
  GDBusMethodInvocation *invocation, gpointer daemon);


