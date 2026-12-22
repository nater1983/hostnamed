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

#include <string.h>

#include <gio/gio.h>
#include <glib.h>

#include "rcl-hostname-private.h"
#include "rcl-hardware.h"

/* Parse "xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx" into 16 raw bytes.  Returns
   FALSE for malformed input and for the all-zero / all-0xFF placeholder
   UUIDs firmware uses to mean "not set". */
static gboolean
parse_uuid_bytes( const gchar *str, guchar out[16] )
{
  const gchar *original = str;
  gsize   input_len;
  gsize   n = 0;
  gint    hi = -1;
  guchar  or_all = 0, and_all = 0xff;

  if (str == NULL)
    return FALSE;

  input_len = strlen (str);

  for( ; *str; str++ )
  {
    gint v;

    if( *str == '-' )
      continue;
    v = g_ascii_xdigit_value( *str );
    if( v < 0 )
      return FALSE;
    if( hi < 0 )
      hi = v;
    else
    {
      if( n >= 16 )
        return FALSE;
      out[n] = (guchar)( ( hi << 4 ) | v );
      or_all  |= out[n];
      and_all &= out[n];
      n++;
      hi = -1;
    }
  }

  /* DMI product UUIDs must use canonical 8-4-4-4-12 formatting. */
  if (input_len != 36)
    return FALSE;
  for (gsize i = 0; i < 36; i++) {
    gboolean hyphen = (i == 8 || i == 13 || i == 18 || i == 23);
    if (hyphen != (original[i] == '-'))
      return FALSE;
  }
  return n == 16 && hi < 0 && or_all != 0 && and_all != 0xff;
}

static void
rcl_hostname_do_get_product_uuid( GDBusMethodInvocation *invocation )
{
  gchar          *uuid_str = rcl_hardware_is_container ()
                               ? g_strdup ("")
                               : rcl_hardware_read_dmi (RCL_DMI_PRODUCT_UUID);
  guchar          raw[16];
  GVariantBuilder bytes;

  if( !parse_uuid_bytes( uuid_str, raw ) )
  {
    g_free( uuid_str );
    g_dbus_method_invocation_return_dbus_error( invocation,
      "org.freedesktop.DBus.Error.NotSupported", "Product UUID is not available" );
    return;
  }
  g_free( uuid_str );

  g_variant_builder_init( &bytes, G_VARIANT_TYPE("ay") );
  for( gsize i = 0; i < 16; i++ )
    g_variant_builder_add( &bytes, "y", raw[i] );

  g_dbus_method_invocation_return_value( invocation,
    g_variant_new("(ay)", &bytes) );
}

static void
rcl_hostname_do_get_hardware_serial( GDBusMethodInvocation *invocation )
{
  gchar *prod_s  = rcl_hardware_is_container () ? g_strdup ("") : rcl_hardware_read_dmi (RCL_DMI_PRODUCT_SERIAL);
  gchar *board_s = rcl_hardware_is_container () ? g_strdup ("") : rcl_hardware_read_dmi (RCL_DMI_BOARD_SERIAL);
  gchar *chas_s  = rcl_hardware_is_container () ? g_strdup ("") : rcl_hardware_read_dmi (RCL_DMI_CHASSIS_SERIAL);
  /* Retail boards commonly leave "Default string" / "System Serial Number"
     in some of these; use the first one that holds a real value. */
  gchar *serial  = rcl_hardware_first_usable_dup( prod_s, board_s, chas_s );

  g_free( prod_s ); g_free( board_s ); g_free( chas_s );

  /* No usable DMI serial (e.g. ARM boards such as the Raspberry Pi): use the
     device-tree serial-number property. */
  if( serial[0] == '\0' && !rcl_hardware_is_container () )
  {
    gchar *dt_s = rcl_hardware_read_dt_string( RCL_DT_SERIAL );
    g_free( serial );
    serial = rcl_hardware_first_usable_dup( dt_s, NULL, NULL );
    g_free( dt_s );
  }
  g_dbus_method_invocation_return_value( invocation,
    g_variant_new("(s)", serial) );
  g_free( serial );
}

