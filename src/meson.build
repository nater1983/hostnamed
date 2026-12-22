hostnamed_sources = files(
  'main.c',
  'rcl-hostname.c',
  'rcl-hostname-properties.c',
  'rcl-hostname-describe.c',
  'rcl-hostname-hardware.c',
  'rcl-hostname-tags.c',
  'rcl-hostname-machine-info.c',
  'rcl-hostname-operations.c',
  'rcl-config.c',
  'rcl-hardware.c',
  'rcl-polkit.c',
  'rcl-dbus.c',
)

hostnamed_deps = [
  glib_dep,
  gio_dep,
  gio_unix,
  polkit,
]

hostnamed_inc = [
  config_h_inc,
  include_directories('.'),
]

hostnamed_exe = executable(
  'hostnamed',
  hostnamed_sources,
  dependencies          : hostnamed_deps,
  include_directories   : hostnamed_inc,
  install               : true,
  install_dir           : get_option('libexecdir'),
  gnu_symbol_visibility : 'hidden',
  c_args                : [
    '-DGLIB_DISABLE_DEPRECATION_WARNINGS',
  ],
)
