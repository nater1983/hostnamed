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

#include "config.h"

#include <gio/gio.h>
#include <glib.h>

#include "rcl-hostname.h"
#include "rcl-hostname-private.h"

/* --------------------------------------------------------------------------
   D-Bus property getter
   -------------------------------------------------------------------------- */
GVariant *
rcl_hostname_get_property_value( const gchar *property_name,
                                 GError **error, gpointer user_data )
{
  RclHostnameDaemon        *daemon = RCL_HOSTNAME_DAEMON( user_data );
  RclHostnameDaemonPrivate *priv   = daemon->priv;

#define RETURN_STR(field) \
  return g_variant_new_string( priv->field ? priv->field : "" )

  if( g_strcmp0(property_name, "Hostname"                  ) == 0 ) RETURN_STR(hostname);
  if( g_strcmp0(property_name, "StaticHostname"            ) == 0 ) RETURN_STR(static_hostname);
  if( g_strcmp0(property_name, "PrettyHostname"            ) == 0 ) RETURN_STR(pretty_hostname);
  if( g_strcmp0(property_name, "DefaultHostname"           ) == 0 ) RETURN_STR(default_hostname);
  if( g_strcmp0(property_name, "HostnameSource"            ) == 0 ) RETURN_STR(hostname_source);
  if( g_strcmp0(property_name, "IconName"                  ) == 0 ) RETURN_STR(icon_name);
  if( g_strcmp0(property_name, "Chassis"                   ) == 0 ) RETURN_STR(chassis);
  if( g_strcmp0(property_name, "Deployment"                ) == 0 ) RETURN_STR(deployment);
  if( g_strcmp0(property_name, "Location"                  ) == 0 ) RETURN_STR(location);
  if( g_strcmp0(property_name, "Tags") == 0 ) return g_variant_new_strv((const gchar * const *)priv->tags, -1);
  if( g_strcmp0(property_name, "KernelName"                ) == 0 ) RETURN_STR(kernel_name);
  if( g_strcmp0(property_name, "KernelRelease"             ) == 0 ) RETURN_STR(kernel_release);
  if( g_strcmp0(property_name, "KernelVersion"             ) == 0 ) RETURN_STR(kernel_version);
  if( g_strcmp0(property_name, "OperatingSystemPrettyName" ) == 0 ) RETURN_STR(os_pretty_name);
  if( g_strcmp0(property_name, "OperatingSystemFancyName"  ) == 0 ) RETURN_STR(os_fancy_name);
  if( g_strcmp0(property_name, "OperatingSystemCPEName"    ) == 0 ) RETURN_STR(os_cpe_name);
  if( g_strcmp0(property_name, "OperatingSystemSupportEnd" ) == 0 ) return g_variant_new_uint64(priv->os_support_end);
  if( g_strcmp0(property_name, "HomeURL"                   ) == 0 ) RETURN_STR(os_home_url);
  if( g_strcmp0(property_name, "OperatingSystemImageID"    ) == 0 ) RETURN_STR(os_image_id);
  if( g_strcmp0(property_name, "OperatingSystemImageVersion") == 0 ) RETURN_STR(os_image_version);
  if( g_strcmp0(property_name, "HardwareVendor"            ) == 0 ) RETURN_STR(hw_vendor);
  if( g_strcmp0(property_name, "HardwareModel"             ) == 0 ) RETURN_STR(hw_model);
  if( g_strcmp0(property_name, "HardwareSKU"               ) == 0 ) RETURN_STR(hw_sku);
  if( g_strcmp0(property_name, "HardwareVersion"           ) == 0 ) RETURN_STR(hw_version);
  if( g_strcmp0(property_name, "FirmwareVersion"           ) == 0 ) RETURN_STR(firmware_version);
  if( g_strcmp0(property_name, "FirmwareVendor"            ) == 0 ) RETURN_STR(firmware_vendor);
  if( g_strcmp0(property_name, "ChassisAssetTag"            ) == 0 ) RETURN_STR(chassis_asset_tag);
  if( g_strcmp0(property_name, "MachineID") == 0 ) return priv->machine_id ? g_variant_ref(priv->machine_id) : g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE,NULL,0,1);
  if( g_strcmp0(property_name, "BootID") == 0 ) return priv->boot_id ? g_variant_ref(priv->boot_id) : g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE,NULL,0,1);
  if( g_strcmp0(property_name, "FileSystemID") == 0 ) {
    static const guint8 zero_id[16] = { 0 };
    return priv->file_system_id ? g_variant_ref (priv->file_system_id) :
      g_variant_new_fixed_array (G_VARIANT_TYPE_BYTE, zero_id, 16, 1);
  }
  if( g_strcmp0(property_name, "VSockCID") == 0 ) return g_variant_new_uint32(priv->vsock_cid);
  if( g_strcmp0(property_name, "FirmwareDate"              ) == 0 )
    return g_variant_new_uint64 (priv->firmware_date_usec);

#undef RETURN_STR

  g_set_error( error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_PROPERTY,
               "Unknown property '%s'", property_name );
  return NULL;
}
