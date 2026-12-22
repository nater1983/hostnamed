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
#include <string.h>

#include "rcl-hostname-private.h"
#include "rcl-config.h"

/* --------------------------------------------------------------------------
   Pretty-hostname sanitiser

   Some desktop shells (observed: GNOME Control Center's "Device Name"
   field) call SetPrettyHostname with the *same* dotted/FQDN-style string
   they also pass to SetStaticHostname, rather than a short human label.
   If the incoming pretty name contains a dot and matches that pattern,
   keep only the first label (e.g. "dair.example.net" -> "dair").  A
   pretty name the caller deliberately set with spaces/punctuation but no
   dot is left untouched.
   -------------------------------------------------------------------------- */
static gchar *
rcl_derive_pretty_hostname( const gchar *name )
{
  const gchar *dot;

  if( !name || name[0] == '\0' )
    return g_strdup( "" );

  dot = strchr( name, '.' );
  if( !dot )
    return g_strdup( name );

  /* Only treat it as an FQDN/static hostname (and keep the leading label)
     when the whole string is a valid hostname.  A deliberate human label
     such as "Bob's PC v2.0" is left untouched. */
  if( !rcl_hostname_is_valid( name ) )
    return g_strdup( name );

  return g_strndup( name, (gsize)(dot - name) );
}

static gboolean
rcl_machine_info_value_is_safe (const gchar *value)
{
  const guchar *p;

  if (value == NULL)
    return FALSE;

  for (p = (const guchar *) value; *p; p++)
    if (*p < 0x20 || *p == 0x7f)
      return FALSE;

  return g_utf8_validate (value, -1, NULL);
}

void
rcl_hostname_do_set_machine_info( RclHostnameDaemon *daemon, const gchar *key,
                     const gchar *raw_name, GDBusMethodInvocation *invocation )
{
  GError      *error     = NULL;
  gchar       *sanitised = NULL;
  const gchar *name      = raw_name;

  /* GNOME's "Device Name" field sometimes sends the FQDN it also gave
     SetStaticHostname; reduce it to the first label for PrettyHostname. */
  if( g_strcmp0( key, "PRETTY_HOSTNAME" ) == 0 )
  {
    sanitised = rcl_derive_pretty_hostname( name );
    name = sanitised;
  }

  if( !rcl_machine_info_value_is_safe( name ) )
  {
    g_dbus_method_invocation_return_dbus_error( invocation,
      "org.freedesktop.DBus.Error.InvalidArgs",
      "Invalid machine-info value: control characters are not allowed" );
    g_free( sanitised );
    return;
  }

  if( !write_machine_info_key( key, name, &error ) )
  {
    /* Keep the exported cache truthful if rename succeeded but directory
     * durability confirmation failed. */
    rcl_daemon_sync_dbus_properties( daemon );
    g_dbus_method_invocation_return_dbus_error( invocation,
      "org.freedesktop.DBus.Error.Failed",
      error ? error->message : "Failed to write machine information" );
    g_clear_error( &error );
    g_free( sanitised );
    return;
  }

  /* The file has been committed successfully. Refreshing the cache compares
     old and new values and emits exactly one PropertiesChanged signal only
     when the externally visible value actually changed. */
  rcl_daemon_sync_dbus_properties( daemon );

  g_free( sanitised );
  g_dbus_method_invocation_return_value( invocation, NULL );
}

