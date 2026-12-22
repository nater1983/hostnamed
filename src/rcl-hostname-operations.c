/*
 * Copyright (C) 2026 Nathaniel Russell <naterussell83@gmail.com>
 *
 * Licensed under the GNU General Public License Version 2
 */

#include "config.h"

#include <errno.h>
#include <string.h>
#include <unistd.h>

#include <gio/gio.h>
#include <glib.h>
#include <glib/gstdio.h>

#include "rcl-hostname-private.h"
#include "rcl-config.h"

/* An empty SetHostname request restores the configured static hostname,
 * falling back to os-release DEFAULT_HOSTNAME and then localhost. */
static gchar *
rcl_hostname_get_static_or_default (void)
{
  gchar *fallback = read_first_line (RCL_HOSTNAME_FILE);

  if (fallback && rcl_hostname_is_valid (fallback))
    return fallback;

  g_free (fallback);
  fallback = read_key_value_file (RCL_OS_RELEASE_FILE, "DEFAULT_HOSTNAME");
  if (!fallback || !rcl_hostname_is_valid (fallback)) {
    g_free (fallback);
    fallback = g_strdup ("localhost");
  }
  return fallback;
}

void
rcl_hostname_do_set_hostname( RclHostnameDaemon *daemon, const gchar *name,
                 GDBusMethodInvocation *invocation )
{
  gchar *fallback = NULL;
  const gchar *target = name;

  if (!target || target[0] == '\0') {
    fallback = rcl_hostname_get_static_or_default ();
    target = fallback;
  }

  if (!rcl_hostname_is_valid (target)) {
    g_free (fallback);
    g_dbus_method_invocation_return_dbus_error (invocation,
      "org.freedesktop.DBus.Error.InvalidArgs", "Invalid hostname");
    return;
  }

  if (sethostname (target, strlen (target)) != 0) {
    gchar *message = g_strdup_printf ("sethostname failed: %s", g_strerror (errno));
    g_dbus_method_invocation_return_dbus_error (invocation,
      "org.freedesktop.DBus.Error.Failed", message);
    g_free (message);
    g_free (fallback);
    return;
  }

  g_free (fallback);
  rcl_daemon_sync_dbus_properties (daemon);
  g_dbus_method_invocation_return_value (invocation, NULL);
}

void
rcl_hostname_do_set_static_hostname (RclHostnameDaemon *daemon, const gchar *name,
                        GDBusMethodInvocation *invocation)
{
  GError *error = NULL;
  const gchar *hostname = name ? name : "";

  if (hostname[0] != '\0' && !rcl_hostname_is_valid (hostname)) {
    g_dbus_method_invocation_return_dbus_error (invocation,
      "org.freedesktop.DBus.Error.InvalidArgs", "Invalid static hostname");
    return;
  }

  if (hostname[0] != '\0') {
    gchar *old_contents = NULL;
    gsize old_length = 0;
    gboolean old_exists = FALSE;
    gchar *content;
    gboolean written;

    /*
     * Snapshot the prior file so a kernel hostname failure does not leave
     * the persistent hostname changed while the D-Bus call reports failure.
     * Missing files are normal; other read failures must abort before write.
     */
    if (g_file_get_contents (RCL_HOSTNAME_FILE, &old_contents,
                             &old_length, &error)) {
      old_exists = TRUE;
    } else if (g_error_matches (error, G_FILE_ERROR, G_FILE_ERROR_NOENT)) {
      g_clear_error (&error);
    } else {
      g_dbus_method_invocation_return_dbus_error (invocation,
        "org.freedesktop.DBus.Error.Failed",
        error ? error->message : "Failed to read previous static hostname");
      g_clear_error (&error);
      return;
    }

    content = g_strdup_printf ("%s\n", hostname);
    written = atomic_replace_file (RCL_HOSTNAME_FILE, content,
                                  strlen (content), &error);
    g_free (content);
    if (!written) {
      /* A directory-fsync failure can occur after rename has taken effect.
       * Refresh even on error so the D-Bus cache reflects the actual file. */
      rcl_daemon_sync_dbus_properties (daemon);
      g_dbus_method_invocation_return_dbus_error (invocation,
        "org.freedesktop.DBus.Error.Failed",
        error ? error->message : "Failed to write static hostname");
      g_clear_error (&error);
      g_free (old_contents);
      return;
    }

    if (sethostname (hostname, strlen (hostname)) != 0) {
      int saved_errno = errno;
      GError *rollback_error = NULL;
      gboolean rolled_back;

      if (old_exists) {
        rolled_back = atomic_replace_file (RCL_HOSTNAME_FILE, old_contents,
                                           old_length, &rollback_error);
      } else {
        if (g_unlink (RCL_HOSTNAME_FILE) == 0)
          rolled_back = sync_parent_directory (RCL_HOSTNAME_FILE,
                                               &rollback_error);
        else if (errno == ENOENT)
          rolled_back = TRUE;
        else {
          rolled_back = FALSE;
          g_set_error (&rollback_error, G_IO_ERROR,
                       g_io_error_from_errno (errno),
                       "remove newly created %s: %s",
                       RCL_HOSTNAME_FILE, g_strerror (errno));
        }
      }

      if (!rolled_back) {
        g_warning ("Could not roll back %s after sethostname failure: %s",
                   RCL_HOSTNAME_FILE,
                   rollback_error ? rollback_error->message : "unknown error");
      }
      g_clear_error (&rollback_error);
      g_free (old_contents);

      /* Reflect the actual on-disk state even if rollback itself failed. */
      rcl_daemon_sync_dbus_properties (daemon);
      {
        gchar *message = g_strdup_printf ("sethostname(%s) failed: %s",
                                          hostname, g_strerror (saved_errno));
        g_dbus_method_invocation_return_dbus_error (invocation,
          "org.freedesktop.DBus.Error.Failed", message);
        g_free (message);
      }
      return;
    }

    g_free (old_contents);
  } else {
    if (g_unlink (RCL_HOSTNAME_FILE) == 0) {
      if (!sync_parent_directory (RCL_HOSTNAME_FILE, &error)) {
        rcl_daemon_sync_dbus_properties (daemon);
        g_dbus_method_invocation_return_dbus_error (invocation,
          "org.freedesktop.DBus.Error.Failed",
          error ? error->message : "Failed to sync static hostname directory");
        g_clear_error (&error);
        return;
      }
    } else if (errno != ENOENT) {
      {
        gchar *message = g_strdup_printf ("Cannot remove static hostname file %s: %s",
                                          RCL_HOSTNAME_FILE, g_strerror (errno));
        g_dbus_method_invocation_return_dbus_error (invocation,
          "org.freedesktop.DBus.Error.Failed", message);
        g_free (message);
      }
      return;
    }

    /* Removing the static hostname resets the kernel hostname to the
     * distribution default, matching hostname1's fallback semantics. */
    gchar *fallback = rcl_hostname_get_static_or_default ();
    if (sethostname (fallback, strlen (fallback)) != 0) {
      gchar *message = g_strdup_printf ("sethostname(%s) failed: %s",
                                        fallback, g_strerror (errno));
      g_free (fallback);
      rcl_daemon_sync_dbus_properties (daemon);
      g_dbus_method_invocation_return_dbus_error (invocation,
        "org.freedesktop.DBus.Error.Failed", message);
      g_free (message);
      return;
    }
    g_free (fallback);
  }

  rcl_daemon_sync_dbus_properties (daemon);
  g_dbus_method_invocation_return_value (invocation, NULL);
}
