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

#include "rcl-hostname.h"
#include "rcl-dbus.h"

#include <polkit/polkit.h>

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


/*
 * Private state shared only by the hostname daemon implementation modules.
 * Keep this out of rcl-hostname.h: it is not part of the public daemon API.
 */
/* Internal hostname validation shared with the property refresh module. */
gboolean rcl_hostname_is_valid (const gchar *name);

/* Operations implemented in dedicated private modules. */
void rcl_hostname_do_describe (RclHostnameDaemon *daemon,
                               GDBusMethodInvocation *invocation);

/* Machine-info updates, called after Polkit authorization. */
void rcl_hostname_do_set_machine_info (RclHostnameDaemon *daemon,
                                       const gchar *key,
                                       const gchar *name,
                                       GDBusMethodInvocation *invocation);

/* Machine tag updates, called after Polkit authorization. */
void rcl_hostname_do_set_tags (RclHostnameDaemon *daemon,
                               GVariant *parameters,
                               gboolean add_remove,
                               GDBusMethodInvocation *invocation);

/* Read-only hardware identity methods, called after Polkit authorization. */
void rcl_hostname_do_get_product_uuid (GDBusMethodInvocation *invocation);
void rcl_hostname_do_get_hardware_serial (GDBusMethodInvocation *invocation);

struct _RclHostnameDaemonPrivate
{
  GDBusConnection  *connection;
  GDBusNodeInfo    *introspection;
  guint             registration_id;
  guint64           registration_generation;
  gboolean          debug;

  /* Cached PolKit authority handle, fetched once at startup. */
  PolkitAuthority  *authority;

  /* Cached property values. */
  gchar *hostname;
  gchar *static_hostname;
  gchar *pretty_hostname;
  gchar *default_hostname;
  gchar *hostname_source;
  gchar *icon_name;
  gchar *chassis;
  gchar *deployment;
  gchar *location;
  gchar **tags;
  gchar *kernel_name;
  gchar *kernel_release;
  gchar *kernel_version;
  gchar *os_pretty_name;
  gchar *os_fancy_name;
  gchar *os_cpe_name;
  guint64 os_support_end;
  gchar *os_home_url;
  gchar *os_image_id;
  gchar *os_image_version;
  gchar *hw_vendor;
  gchar *hw_model;
  gchar *hw_sku;
  gchar *hw_version;
  gchar *firmware_version;
  gchar *firmware_vendor;
  gchar *chassis_asset_tag;
  GVariant *machine_id;
  GVariant *boot_id;
  GVariant *file_system_id;
  guint32 vsock_cid;
  gboolean vsock_cid_initialized;
  gboolean hardware_initialized;
  gchar *hardware_chassis;
  guint64 firmware_date_usec;   /* µs since Unix epoch; G_MAXUINT64 = unknown */
};

/* Transient and persistent hostname operations, after Polkit authorization. */
void rcl_hostname_do_set_hostname (RclHostnameDaemon *daemon,
                                   const gchar *name,
                                   GDBusMethodInvocation *invocation);
void rcl_hostname_do_set_static_hostname (RclHostnameDaemon *daemon,
                                          const gchar *name,
                                          GDBusMethodInvocation *invocation);

/* D-Bus adapter callbacks; private to the daemon implementation. */
GVariant *rcl_hostname_get_property_value (const gchar *property_name,
                                           GError **error, gpointer daemon);
void rcl_hostname_dispatch_method (GDBusConnection *connection,
  const gchar *sender, const gchar *object_path, const gchar *interface_name,
  RclHostnameMethod method, GVariant *parameters,
  GDBusMethodInvocation *invocation, gpointer daemon);
