#pragma once
#include <gio/gio.h>

/* Resolved hostname1 method identifiers used by the D-Bus adapter. */
typedef enum {
  RCL_METHOD_UNKNOWN = 0,
  RCL_METHOD_SET_HOSTNAME,
  RCL_METHOD_SET_STATIC_HOSTNAME,
  RCL_METHOD_SET_PRETTY_HOSTNAME,
  RCL_METHOD_SET_ICON_NAME,
  RCL_METHOD_SET_CHASSIS,
  RCL_METHOD_SET_DEPLOYMENT,
  RCL_METHOD_SET_LOCATION,
  RCL_METHOD_GET_HARDWARE_SERIAL,
  RCL_METHOD_GET_PRODUCT_UUID,
  RCL_METHOD_SET_TAGS,
  RCL_METHOD_ADD_AND_REMOVE_TAGS,
  RCL_METHOD_GET_MACHINE_INFO,
  RCL_METHOD_DESCRIBE,
} RclHostnameMethod;

GDBusNodeInfo *rcl_dbus_introspection_new (GError **error);
guint rcl_dbus_register (GDBusConnection *connection, GDBusNodeInfo *introspection,
                         const GDBusInterfaceVTable *vtable, gpointer user_data,
                         GError **error);

/* Reject writes to the read-only hostname1 properties. */
gboolean rcl_dbus_handle_set_property (GDBusConnection *connection,
  const gchar *sender, const gchar *object_path, const gchar *interface_name,
  const gchar *property_name, GVariant *value, GError **error, gpointer user_data);

GVariant *rcl_dbus_handle_get_property (GDBusConnection *connection,
  const gchar *sender, const gchar *object_path, const gchar *interface_name,
  const gchar *property_name, GError **error, gpointer user_data);
void rcl_dbus_handle_method_call (GDBusConnection *connection,
  const gchar *sender, const gchar *object_path, const gchar *interface_name,
  const gchar *method_name, GVariant *parameters,
  GDBusMethodInvocation *invocation, gpointer user_data);
