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

#include "rcl-hostname-private.h"

static gchar *
json_escape_string( const gchar *s )
{
  GString *out = g_string_new( NULL );

  if( !s )
    return g_string_free( out, FALSE );

  for( const gchar *p = s; *p; p++ )
  {
    guchar c = (guchar) *p;
    switch( c )
    {
      case '"':  g_string_append( out, "\\\"" ); break;
      case '\\': g_string_append( out, "\\\\" ); break;
      case '\b': g_string_append( out, "\\b" );  break;
      case '\f': g_string_append( out, "\\f" );  break;
      case '\n': g_string_append( out, "\\n" );  break;
      case '\r': g_string_append( out, "\\r" );  break;
      case '\t': g_string_append( out, "\\t" );  break;
      default:
        if( c < 0x20 )
          g_string_append_printf( out, "\\u%04x", c );
        else
          g_string_append_c( out, (gchar) c );
        break;
    }
  }

  return g_string_free( out, FALSE );
}

void
rcl_hostname_do_describe (RclHostnameDaemon *daemon, GDBusMethodInvocation *invocation)
{
  RclHostnameDaemonPrivate *priv = daemon->priv;
    GString *js = g_string_new( "{" );

    /* Every string value is JSON-escaped: fields sourced from os-release,
       DMI and the static hostname are not sanitised at their source and may
       contain quotes/backslashes/control characters. */
#define ADD_STR( jname, val )                                       \
    do {                                                            \
      gchar *_e = json_escape_string( (val) );                     \
      g_string_append_printf( js, "\"%s\":\"%s\",", (jname), _e );  \
      g_free( _e );                                                 \
    } while( 0 )

    ADD_STR( "Hostname",                  priv->hostname );
    ADD_STR( "StaticHostname",            priv->static_hostname );
    ADD_STR( "PrettyHostname",            priv->pretty_hostname );
    ADD_STR( "DefaultHostname",           priv->default_hostname );
    ADD_STR( "HostnameSource",            priv->hostname_source );
    ADD_STR( "IconName",                  priv->icon_name );
    ADD_STR( "Chassis",                   priv->chassis );
    ADD_STR( "Deployment",                priv->deployment );
    ADD_STR( "Location",                  priv->location );
    g_string_append(js, "\"Tags\":[");
    for(gsize ti=0; priv->tags && priv->tags[ti]; ti++) { gchar *e=json_escape_string(priv->tags[ti]); if(ti) g_string_append_c(js, ','); g_string_append_printf(js, "\"%s\"", e); g_free(e); }
    g_string_append(js, "],");
    ADD_STR( "KernelName",                priv->kernel_name );
    ADD_STR( "KernelRelease",             priv->kernel_release );
    ADD_STR( "KernelVersion",             priv->kernel_version );
    ADD_STR( "OperatingSystemPrettyName", priv->os_pretty_name );
    ADD_STR( "OperatingSystemFancyName",  priv->os_fancy_name );
    ADD_STR( "OperatingSystemCPEName",    priv->os_cpe_name );
    ADD_STR( "HomeURL",                   priv->os_home_url );
    ADD_STR( "OperatingSystemImageID",    priv->os_image_id );
    ADD_STR( "OperatingSystemImageVersion", priv->os_image_version );
    ADD_STR( "HardwareVendor",            priv->hw_vendor );
    ADD_STR( "HardwareModel",             priv->hw_model );
    ADD_STR( "HardwareSKU",               priv->hw_sku );
    ADD_STR( "HardwareVersion",           priv->hw_version );
    ADD_STR( "FirmwareVersion",           priv->firmware_version );
    ADD_STR( "FirmwareVendor",             priv->firmware_vendor );
    ADD_STR( "ChassisAssetTag",            priv->chassis_asset_tag );

#undef ADD_STR

    /* Numeric and byte-array properties finish the JSON object. */
    g_string_append_printf(js, "\"OperatingSystemSupportEnd\":%" G_GUINT64_FORMAT ",", priv->os_support_end);
    g_string_append(js, "\"MachineID\":[");
    if(priv->machine_id) { gsize n=0; const guint8 *p=g_variant_get_fixed_array(priv->machine_id,&n,1); for(gsize i=0;i<n;i++) { if(i) g_string_append_c(js,','); g_string_append_printf(js,"%u",p[i]); } }
    g_string_append(js, "],\"BootID\":[");
    if(priv->boot_id) { gsize n=0; const guint8 *p=g_variant_get_fixed_array(priv->boot_id,&n,1); for(gsize i=0;i<n;i++) { if(i) g_string_append_c(js,','); g_string_append_printf(js,"%u",p[i]); } }
    g_string_append(js, "],\"FileSystemID\":[");
    if(priv->file_system_id) { gsize n=0; const guint8 *p=g_variant_get_fixed_array(priv->file_system_id,&n,1); for(gsize i=0;i<n;i++) { if(i) g_string_append_c(js,','); g_string_append_printf(js,"%u",p[i]); } }
    g_string_append_printf(js, "],\"VSockCID\":%u,\"FirmwareDate\":%" G_GUINT64_FORMAT "}",
                           priv->vsock_cid, priv->firmware_date_usec);

    g_dbus_method_invocation_return_value( invocation,
      g_variant_new("(s)", js->str) );
    g_string_free( js, TRUE );
    return;
  
}
