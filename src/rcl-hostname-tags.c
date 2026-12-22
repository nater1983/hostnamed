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
#include "rcl-config.h"

/* Machine tags use the machine-info TAGS field as a colon-separated list. */
static gboolean machine_tag_valid(const gchar *tag)
{
  gsize n = tag ? strlen(tag) : 0;
  if(n == 0 || n > 255) return FALSE;
  for(const gchar *p=tag; *p; p++)
    if(!(g_ascii_isalnum(*p) || *p == '-' || *p == '.')) return FALSE;
  return TRUE;
}

void rcl_hostname_do_set_tags(RclHostnameDaemon *daemon, GVariant *parameters,
                        gboolean add_remove, GDBusMethodInvocation *invocation)
{
  GVariant *addv=NULL, *removev=NULL;
  GVariantIter iter;
  const gchar *tag;
  GPtrArray *tags=g_ptr_array_new_with_free_func(g_free);
  gchar *existing=NULL, *joined=NULL;
  GError *error=NULL;

  if(add_remove) g_variant_get(parameters,"(@as@as)",&addv,&removev);
  else g_variant_get(parameters,"(@as)",&addv);

  if(add_remove) {
    existing=read_key_value_file(RCL_MACHINE_INFO_FILE,"TAGS");
    if(existing && *existing) {
      gchar **old=g_strsplit(existing,":",-1);
      for(gsize i=0;old[i];i++) if(machine_tag_valid(old[i])) g_ptr_array_add(tags,g_strdup(old[i]));
      g_strfreev(old);
    }
    g_variant_iter_init(&iter,removev);
    while(g_variant_iter_next(&iter,"&s",&tag)) {
      if(!machine_tag_valid(tag)) { g_dbus_method_invocation_return_error(invocation,G_DBUS_ERROR,G_DBUS_ERROR_INVALID_ARGS,"Invalid machine tag"); goto out; }
      for(guint i=0;i<tags->len;) {
        if(g_strcmp0(g_ptr_array_index(tags,i),tag)==0) g_ptr_array_remove_index(tags,i);
        else i++;
      }
    }
  }
  g_variant_iter_init(&iter,addv);
  while(g_variant_iter_next(&iter,"&s",&tag)) {
    if(!machine_tag_valid(tag)) { g_dbus_method_invocation_return_error(invocation,G_DBUS_ERROR,G_DBUS_ERROR_INVALID_ARGS,"Invalid machine tag"); goto out; }
    gboolean found=FALSE;
    for(guint i=0;i<tags->len;i++) if(g_strcmp0(g_ptr_array_index(tags,i),tag)==0) {found=TRUE;break;}
    if(!found) g_ptr_array_add(tags,g_strdup(tag));
  }
  for(guint i=0;i<tags->len;i++) for(guint j=i+1;j<tags->len;j++)
    if(g_strcmp0(g_ptr_array_index(tags,i),g_ptr_array_index(tags,j))>0) {
      gpointer tmp=g_ptr_array_index(tags,i); g_ptr_array_index(tags,i)=g_ptr_array_index(tags,j); g_ptr_array_index(tags,j)=tmp;
    }
  GString *s=g_string_new(NULL);
  for(guint i=0;i<tags->len;i++) { if(i) g_string_append_c(s,':'); g_string_append(s,g_ptr_array_index(tags,i)); }
  joined=g_string_free(s,FALSE);
  if(!write_machine_info_key("TAGS",joined,&error)) {
    rcl_daemon_sync_dbus_properties(daemon);
    g_dbus_method_invocation_return_dbus_error(invocation,
      "org.freedesktop.DBus.Error.Failed",
      error ? error->message : "Failed to write machine tags");
    g_clear_error(&error); goto out;
  }
  rcl_daemon_sync_dbus_properties(daemon);
  g_dbus_method_invocation_return_value(invocation,NULL);
out:
  g_free(existing); g_free(joined); g_ptr_array_unref(tags);
  g_clear_pointer(&addv,g_variant_unref); g_clear_pointer(&removev,g_variant_unref);
}
