project('pcmanfm', 'c',
  version: '1.4.0',
  license: 'GPL-2.0-or-later',
  default_options: ['c_std=gnu99', 'warning_level=1', 'buildtype=release', 'strip=true'],
  meson_version: '>=0.64.0',
)

cc = meson.get_compiler('c')
fs = import('fs')
i18n = import('i18n')

prefix = get_option('prefix')
datadir = join_paths(prefix, get_option('datadir'))
libdir = join_paths(prefix, get_option('libdir'))
sysconfdir = join_paths(prefix, get_option('sysconfdir'))

gettext_package = 'pcmanfm'

# overrides the libfm-archive dependencies below
subproject('libfm-archive')

# ---------------------------------------------------------------------------
# dependencies (mirrors configure.ac's gio_modules/fm_modules)
# ---------------------------------------------------------------------------
gio_deps = [
  dependency('gthread-2.0'),
  dependency('gio-unix-2.0', version: '>=2.18.0'),
]
fm_deps = gio_deps + [
  dependency('glib-2.0'),
  dependency('pango', version: '>=1.20.0'),
  dependency('libfm-archive', version: '>=1.0'),
  dependency('gtk+-3.0'),
  dependency('libfm-archive-gtk3', version: '>=1.0.1'),
]

add_project_arguments('-Wno-deprecated-declarations', language: 'c')

# large file support, matches configure.ac's --enable-largefile default=yes
add_project_arguments(
  '-D_LARGEFILE_SOURCE', '-D_REENTRANT', '-D_FILE_OFFSET_BITS=64',
  '-D_LARGEFILE64_SOURCE',
  language: 'c',
)

enable_debug = get_option('buildtype').startswith('debug')
if enable_debug
  add_project_arguments('-DG_ENABLE_DEBUG', language: 'c')
else
  add_project_arguments('-DG_DISABLE_ASSERT', '-DG_DISABLE_CHECKS', language: 'c')
endif

config_h = configuration_data()
config_h.set_quoted('GETTEXT_PACKAGE', gettext_package)
config_h.set_quoted('PACKAGE_VERSION', meson.project_version())
configure_file(output: 'config.h', configuration: config_h)
config_h_inc = include_directories('.')

subdir('src')
subdir('data')
