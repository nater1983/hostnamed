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

#define _GNU_SOURCE

#include "config.h"

#include <fcntl.h>
#include <linux/fs.h>
#include <linux/vm_sockets.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

#include <gio/gio.h>
#include <glib.h>

#include "rcl-hostname.h"
#include "rcl-hostname-private.h"
#include "rcl-config.h"
#include "rcl-hardware.h"

#ifndef IOCTL_VM_SOCKETS_GET_LOCAL_CID
#define IOCTL_VM_SOCKETS_GET_LOCAL_CID _IO(7, 0xb9)
#endif
#ifndef VMADDR_CID_LOCAL
#define VMADDR_CID_LOCAL 1
#endif
#ifndef VMADDR_CID_HOST
#define VMADDR_CID_HOST 2
#endif
#ifndef VMADDR_CID_ANY
#define VMADDR_CID_ANY 0xffffffffU
#endif

#ifndef FS_IOC_GETFSUUID
/* FS_IOC_GETFSUUID was added in Linux 6.9. Keep the UAPI layout local so
 * this still builds with older Slackware kernel headers. */
struct fsuuid2 {
  guint8 len;
  guint8 uuid[16];
};
#define FS_IOC_GETFSUUID _IOR(0x15, 0, struct fsuuid2)
#endif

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

/* Parse fixed-width machine-id and boot-id encodings. Invalid or unavailable
 * IDs remain all-zero rather than becoming partially decoded. */
static gboolean
parse_id128_string (const gchar *text, gboolean hyphenated, guint8 out[16])
{
  gsize expected = hyphenated ? 36 : 32;
  gsize n = 0;
  gint high = -1;

  if (text == NULL || strlen (text) != expected)
    return FALSE;

  for (gsize i = 0; i < expected; i++) {
    gboolean is_hyphen = hyphenated &&
                         (i == 8 || i == 13 || i == 18 || i == 23);
    if (is_hyphen) {
      if (text[i] != '-')
        return FALSE;
      continue;
    }
    if (text[i] == '-')
      return FALSE;

    gint digit = g_ascii_xdigit_value (text[i]);
    if (digit < 0)
      return FALSE;
    if (high < 0)
      high = digit;
    else {
      if (n >= 16)
        return FALSE;
      out[n++] = (guint8) ((high << 4) | digit);
      high = -1;
    }
  }
  return n == 16 && high < 0;
}

/* --------------------------------------------------------------------------
   Property refresh
   -------------------------------------------------------------------------- */

/*
 * Populate (or refresh) all cached properties from the underlying sources,
 * then emit PropertiesChanged for anything that actually changed.
 */
static void
rcl_daemon_sync_dbus_properties_internal( RclHostnameDaemon *daemon,
                                         gboolean refresh_hardware )
{
  RclHostnameDaemonPrivate *priv = daemon->priv;
  struct utsname uts;
  gchar *tmp;

  GVariantBuilder changed_props;
  gboolean any_changed = FALSE;

  g_variant_builder_init( &changed_props, G_VARIANT_TYPE("a{sv}") );

#define UPDATE_STR_PROP( field, new_val, dbus_name )              \
  do {                                                            \
    gchar *_nv = (new_val);                                       \
    if( g_strcmp0( priv->field, _nv ) != 0 )                     \
    {                                                             \
      g_free( priv->field );                                      \
      priv->field = _nv ? g_strdup(_nv) : g_strdup("");          \
      g_variant_builder_add( &changed_props, "{sv}",             \
                             dbus_name,                           \
                             g_variant_new_string(priv->field) );\
      any_changed = TRUE;                                         \
    }                                                             \
    g_free( _nv );                                                \
  } while(0)

  /* ---- transient hostname ---- */
  {
    gchar buf[256] = {0};
    if( gethostname( buf, sizeof(buf) - 1 ) == 0 )
      tmp = g_strdup( buf );
    else
      tmp = g_strdup( "" );
    UPDATE_STR_PROP( hostname, tmp, "Hostname" );
  }

  /* ---- static hostname ---- */
  UPDATE_STR_PROP( static_hostname,
                   read_first_line( RCL_HOSTNAME_FILE ),
                   "StaticHostname" );

  /* ---- /etc/machine-info fields ---- */
  UPDATE_STR_PROP( pretty_hostname,
                   read_key_value_file( RCL_MACHINE_INFO_FILE, "PRETTY_HOSTNAME" ),
                   "PrettyHostname" );

  UPDATE_STR_PROP( deployment,
                   read_key_value_file( RCL_MACHINE_INFO_FILE, "DEPLOYMENT" ),
                   "Deployment" );

  UPDATE_STR_PROP( location,
                   read_key_value_file( RCL_MACHINE_INFO_FILE, "LOCATION" ),
                   "Location" );

  {
    gchar *raw_tags = read_key_value_file(RCL_MACHINE_INFO_FILE, "TAGS");
    gchar **new_tags = (raw_tags && raw_tags[0]) ? g_strsplit(raw_tags, ":", -1) : g_new0(gchar *, 1);
    gboolean tags_changed = priv->tags == NULL;
    if(!tags_changed) {
      gsize ti = 0;
      while(priv->tags[ti] && new_tags[ti] &&
            g_strcmp0(priv->tags[ti], new_tags[ti]) == 0) ti++;
      tags_changed = (priv->tags[ti] != NULL || new_tags[ti] != NULL);
    }
    if(tags_changed) {
      g_strfreev(priv->tags); priv->tags = g_strdupv(new_tags);
      g_variant_builder_add(&changed_props, "{sv}", "Tags", g_variant_new_strv((const gchar * const *)priv->tags, -1));
      any_changed = TRUE;
    }
    g_strfreev(new_tags); g_free(raw_tags);
  }

  /* Only explicit full refreshes perform hardware discovery. */
  if (refresh_hardware && !priv->hardware_initialized) {
    RclHardwareSnapshot *hw = rcl_hardware_snapshot_new ();
    g_free (priv->hardware_chassis);
    priv->hardware_chassis = g_strdup (hw->chassis);
    UPDATE_STR_PROP (hw_vendor, g_strdup (hw->vendor), "HardwareVendor");
    UPDATE_STR_PROP (hw_model, g_strdup (hw->model), "HardwareModel");
    UPDATE_STR_PROP (hw_sku, g_strdup (hw->sku), "HardwareSKU");
    UPDATE_STR_PROP (hw_version, g_strdup (hw->version), "HardwareVersion");
    UPDATE_STR_PROP (firmware_version, g_strdup (hw->firmware_version), "FirmwareVersion");
    UPDATE_STR_PROP (firmware_vendor, g_strdup (hw->firmware_vendor), "FirmwareVendor");
    UPDATE_STR_PROP (chassis_asset_tag, g_strdup (hw->chassis_asset_tag), "ChassisAssetTag");
    if (priv->firmware_date_usec != hw->firmware_date_usec) {
      priv->firmware_date_usec = hw->firmware_date_usec;
      g_variant_builder_add (&changed_props, "{sv}", "FirmwareDate", g_variant_new_uint64 (hw->firmware_date_usec));
      any_changed = TRUE;
    }
    rcl_hardware_snapshot_free (hw);
    priv->hardware_initialized = TRUE;
  }

  /* Machine-info overrides cached hardware chassis. */
  {
    gchar *chassis_val = read_key_value_file (RCL_MACHINE_INFO_FILE, "CHASSIS");
    gchar *icon_val = read_key_value_file (RCL_MACHINE_INFO_FILE, "ICON_NAME");
    if (!chassis_val || !*chassis_val) {
      g_free (chassis_val);
      chassis_val = g_strdup (priv->hardware_chassis ? priv->hardware_chassis : "");
    }
    if (!icon_val || !*icon_val) {
      g_free (icon_val);
      icon_val = g_strdup (rcl_hardware_chassis_to_icon_name (chassis_val));
    }
    UPDATE_STR_PROP (chassis, chassis_val, "Chassis");
    UPDATE_STR_PROP (icon_name, icon_val, "IconName");
  }

  /* ---- DefaultHostname: os-release DEFAULT_HOSTNAME, else "localhost" ---- */
  {
    gchar *def = read_key_value_file( RCL_OS_RELEASE_FILE, "DEFAULT_HOSTNAME" );
    if( !def || !rcl_hostname_is_valid( def ) )
    {
      g_free( def );
      def = g_strdup( "localhost" );
    }
    UPDATE_STR_PROP( default_hostname, def, "DefaultHostname" );
  }

  /* ---- HostnameSource ----
     static    – a static hostname is configured
     transient – none configured, kernel hostname was set to something else
     default   – none configured, kernel hostname unset or equal to default */
  {
    const gchar *src;
    if( priv->static_hostname && priv->static_hostname[0] != '\0' )
      src = "static";
    else if( priv->hostname && priv->hostname[0] != '\0' &&
             g_strcmp0( priv->hostname, "(none)" ) != 0 &&
             g_strcmp0( priv->hostname, priv->default_hostname ) != 0 )
      src = "transient";
    else
      src = "default";
    UPDATE_STR_PROP( hostname_source, g_strdup(src), "HostnameSource" );
  }

  /* ---- kernel info from uname(2) ---- */
  if( uname( &uts ) == 0 )
  {
    UPDATE_STR_PROP( kernel_name,    g_strdup(uts.sysname),  "KernelName" );
    UPDATE_STR_PROP( kernel_release, g_strdup(uts.release),  "KernelRelease" );
    UPDATE_STR_PROP( kernel_version, g_strdup(uts.version),  "KernelVersion" );
  }

  /* ---- /etc/os-release ---- */
  UPDATE_STR_PROP( os_pretty_name,
                   read_key_value_file( RCL_OS_RELEASE_FILE, "PRETTY_NAME" ),
                   "OperatingSystemPrettyName" );

  UPDATE_STR_PROP( os_fancy_name,
                   read_key_value_file( RCL_OS_RELEASE_FILE, "FANCY_NAME" ),
                   "OperatingSystemFancyName" );

  UPDATE_STR_PROP( os_cpe_name,
                   read_key_value_file( RCL_OS_RELEASE_FILE, "CPE_NAME" ),
                   "OperatingSystemCPEName" );

  UPDATE_STR_PROP( os_home_url,
                   read_key_value_file( RCL_OS_RELEASE_FILE, "HOME_URL" ),
                   "HomeURL" );

  UPDATE_STR_PROP( os_image_id,
                   read_key_value_file( RCL_OS_RELEASE_FILE, "IMAGE_ID" ),
                   "OperatingSystemImageID" );

  UPDATE_STR_PROP( os_image_version,
                   read_key_value_file( RCL_OS_RELEASE_FILE, "IMAGE_VERSION" ),
                   "OperatingSystemImageVersion" );

  {
    gchar *support_end=read_key_value_file(RCL_OS_RELEASE_FILE,"SUPPORT_END");
    guint64 usec=G_MAXUINT64;
    if(support_end && support_end[0]) {
      struct tm tm={0}; int y=0,m=0,d=0;
      if(sscanf(support_end,"%4d-%2d-%2d",&y,&m,&d)==3 && m>=1 && m<=12 && d>=1 && d<=31) {
        tm.tm_year=y-1900; tm.tm_mon=m-1; tm.tm_mday=d;
        time_t t=timegm(&tm);
        if(t!=(time_t)-1) usec=(guint64)t*G_USEC_PER_SEC;
      }
    }
    g_free(support_end);
    if(priv->os_support_end!=usec) {
      priv->os_support_end=usec;
      g_variant_builder_add(&changed_props,"{sv}","OperatingSystemSupportEnd",g_variant_new_uint64(usec));
      any_changed=TRUE;
    }
  }

  {
    const gchar *paths[]={"/etc/machine-id","/proc/sys/kernel/random/boot_id"};
    GVariant **slots[]={&priv->machine_id,&priv->boot_id};
    const gchar *names[]={"MachineID","BootID"};
    for(guint bi=0;bi<2;bi++) {
      gchar *id=read_first_line(paths[bi]);
      guchar bytes[16]={0};
      (void) parse_id128_string (id, bi == 1, bytes);
      GVariant *nv=g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE,bytes,16,sizeof(guchar));
      if(!*slots[bi]) {
        g_clear_pointer(slots[bi],g_variant_unref);
        *slots[bi]=g_variant_ref_sink(nv);
        g_variant_builder_add(&changed_props,"{sv}",names[bi],*slots[bi]);
        any_changed=TRUE;
      } else {
        g_variant_unref(nv);
      }
      g_free(id);
    }
  }

  if (priv->file_system_id == NULL) {
    struct fsuuid2 fs_uuid = { 0 };
    guint8 bytes[16] = { 0 };
    int fd = open ("/var", O_RDONLY | O_CLOEXEC | O_DIRECTORY);

    if (fd >= 0) {
      if (ioctl (fd, FS_IOC_GETFSUUID, &fs_uuid) == 0 &&
          fs_uuid.len == sizeof (fs_uuid.uuid))
        memcpy (bytes, fs_uuid.uuid, sizeof (bytes));
      close (fd);
    }

    priv->file_system_id = g_variant_ref_sink (
      g_variant_new_fixed_array (G_VARIANT_TYPE_BYTE, bytes, sizeof (bytes), 1));
    g_variant_builder_add (&changed_props, "{sv}", "FileSystemID",
                           priv->file_system_id);
    any_changed = TRUE;
  }

  if (!priv->vsock_cid_initialized) {
    guint32 cid = G_MAXUINT32;
    int fd = open ("/dev/vsock", O_RDONLY | O_CLOEXEC);

    if (fd >= 0) {
      guint32 local_cid = VMADDR_CID_ANY;
      if (ioctl (fd, IOCTL_VM_SOCKETS_GET_LOCAL_CID, &local_cid) == 0 &&
          local_cid != VMADDR_CID_LOCAL &&
          local_cid != VMADDR_CID_HOST &&
          local_cid != VMADDR_CID_ANY)
        cid = local_cid;
      close (fd);
    }

    priv->vsock_cid = cid;
    priv->vsock_cid_initialized = TRUE;
    g_variant_builder_add (&changed_props, "{sv}", "VSockCID",
                           g_variant_new_uint32 (cid));
    any_changed = TRUE;
  }

#undef UPDATE_STR_PROP

  /* Emit PropertiesChanged only if something actually changed */
  if( any_changed && priv->connection && priv->registration_id > 0 )
  {
    GError *err = NULL;
    g_dbus_connection_emit_signal(
      priv->connection,
      NULL,
      "/org/freedesktop/hostname1",
      "org.freedesktop.DBus.Properties",
      "PropertiesChanged",
      g_variant_new( "(sa{sv}as)",
                     "org.freedesktop.hostname1",
                     &changed_props,
                     NULL ),
      &err );

    if( err )
    {
      g_warning( "PropertiesChanged emission failed: %s", err->message );
      g_error_free( err );
    }
  }
  else
  {
    g_variant_builder_clear( &changed_props );
  }
}

void
rcl_daemon_sync_dbus_properties (RclHostnameDaemon *daemon)
{
  rcl_daemon_sync_dbus_properties_internal (daemon, TRUE);
}

void
rcl_daemon_sync_config_properties (RclHostnameDaemon *daemon)
{
  rcl_daemon_sync_dbus_properties_internal (daemon, FALSE);
}
