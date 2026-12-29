project('libfm-archive', 'c',
  version: '1.4.1',
  license: 'GPL-2.0-or-later',
  default_options: ['c_std=gnu99', 'warning_level=1', 'buildtype=release', 'strip=true'],
  meson_version: '>=0.64.0',
)

cc = meson.get_compiler('c')

fs = import('fs')
gnome = import('gnome')
i18n = import('i18n')
pkgconfig = import('pkgconfig')

# ---------------------------------------------------------------------------
# options (mirrors autotools --with-gtk=3 --disable-old-actions --disable-demo
# --disable-gtk-doc --disable-udisks --disable-exif switches). udisks and the
# demo file manager are permanently dropped (dead weight: pcmanfm never used
# either, and this is a personal fork, not a general-purpose libfm), so
# there's no option for them any more -- only exif stays configurable.
# ---------------------------------------------------------------------------
with_gtk = get_option('gtk')              # '3', '2' or 'none'
enable_exif_opt = get_option('exif')      # 'auto', 'true', 'false'

fmlibver = '1.0'
abi_major = '4'          # from autotools -version-info 6:1:2 -> .so.4
pkg_name = 'libfm-archive'

prefix = get_option('prefix')
datadir = join_paths(prefix, get_option('datadir'))
libdir = join_paths(prefix, get_option('libdir'))
sysconfdir = join_paths(prefix, get_option('sysconfdir'))
# autotools fixes up sysconfdir=/usr/etc -> /etc when prefix=/usr; Meson's
# default sysconfdir option already does the same (relative '/etc' when
# prefix is /usr), so no special-casing is required here.
includedir = join_paths(prefix, get_option('includedir'))
localedir = join_paths(prefix, get_option('localedir'))

pkgincludedir = join_paths(includedir, pkg_name + '-' + fmlibver)

# ---------------------------------------------------------------------------
# dependencies
# ---------------------------------------------------------------------------
glib_dep = dependency('glib-2.0', version: '>=2.26.0')
gobject_dep = dependency('gobject-2.0')
gthread_dep = dependency('gthread-2.0')
gio_dep = dependency('gio-2.0', version: '>=2.26.0')
gio_unix_dep = dependency('gio-unix-2.0')
menu_cache_dep = dependency('libmenu-cache', version: '>=0.3.2')
libarchive_dep = dependency('libarchive', version: '>=3.0.0')

gio_deps = [glib_dep, gobject_dep, gthread_dep, gio_dep, gio_unix_dep]

gtk_dep = disabler()
pango_dep = disabler()
cairo_dep = disabler()
have_gtk = false
if with_gtk == '3'
  gtk_dep = dependency('gtk+-3.0')
  pango_dep = dependency('pango', version: '>=1.16.0')
  cairo_dep = dependency('cairo', version: '>=1.8.0')
  have_gtk = true
  libfm_gtk_pc_name = 'libfm-archive-gtk3'
elif with_gtk == '2'
  gtk_dep = dependency('gtk+-2.0', version: '>=2.18.0')
  pango_dep = dependency('pango', version: '>=1.16.0')
  cairo_dep = dependency('cairo', version: '>=1.8.0')
  have_gtk = true
  libfm_gtk_pc_name = 'libfm-archive-gtk'
else
  libfm_gtk_pc_name = ''
endif

have_udisks = false

have_exif = false
exif_dep = disabler()
if enable_exif_opt != 'false'
  exif_dep = dependency('libexif', required: enable_exif_opt == 'true')
  have_exif = exif_dep.found()
endif

# glib >= 2.27 uses x-scheme-handler/* instead of the old GIO extension point
have_scheme_handler = glib_dep.version().version_compare('>=2.27.0')

have_menu_cache_dir_list_children = cc.has_function('menu_cache_dir_list_children',
  dependencies: menu_cache_dep)

intl_dep = dependency('intl', required: false)
m_dep = cc.find_library('m', required: false)
dl_dep = cc.find_library('dl', required: false)

# ---------------------------------------------------------------------------
# config.h
# ---------------------------------------------------------------------------
cdata = configuration_data()
cdata.set_quoted('PACKAGE', pkg_name)
cdata.set_quoted('PACKAGE_NAME', pkg_name)
cdata.set_quoted('PACKAGE_VERSION', meson.project_version())
cdata.set_quoted('PACKAGE_STRING', pkg_name + ' ' + meson.project_version())
cdata.set_quoted('PACKAGE_TARNAME', pkg_name)
cdata.set_quoted('PACKAGE_BUGREPORT', 'http://pcmanfm.sourceforge.net/')
cdata.set_quoted('PACKAGE_URL', 'http://pcmanfm.sourceforge.net/')
cdata.set_quoted('VERSION', meson.project_version())
cdata.set_quoted('GETTEXT_PACKAGE', 'libfm')
cdata.set10('ENABLE_NLS', true)

cdata.set10('HAVE_DECL_ENVIRON', cc.has_header_symbol('unistd.h', 'environ'))
cdata.set10('HAVE_MENU_CACHE_DIR_LIST_CHILDREN', have_menu_cache_dir_list_children)

foreach h : ['dlfcn.h', 'inttypes.h', 'locale.h', 'stdint.h', 'stdio.h',
             'stdlib.h', 'strings.h', 'string.h', 'sys/stat.h', 'sys/types.h',
             'unistd.h']
  if cc.has_header(h)
    cdata.set10('HAVE_' + h.underscorify().to_upper(), true)
  endif
endforeach

cdata.set10('HAVE_GETTEXT', true)
cdata.set10('HAVE_DCGETTEXT', true)
cdata.set10('HAVE_BIND_TEXTDOMAIN_CODESET',
  cc.has_function('bind_textdomain_codeset', dependencies: intl_dep))
cdata.set10('HAVE_LC_MESSAGES', true)
cdata.set10('STDC_HEADERS', true)

if have_udisks
  cdata.set10('USE_UDISKS', true)
endif
if have_exif
  cdata.set10('USE_EXIF', true)
endif
if have_scheme_handler
  cdata.set10('HAVE_SCHEME_HANDLER', true)
endif

cdata.set10('_LARGEFILE64_SOURCE', true)
cdata.set('_FILE_OFFSET_BITS', 64)

configure_file(output: 'config.h', configuration: cdata)
config_h_inc = include_directories('.')

add_project_arguments(
  '-DHAVE_CONFIG_H',
  '-D_LARGEFILE_SOURCE', '-D_REENTRANT',
  language: 'c',
)

# disable glib runtime debug checks (matches autotools non-debug default)
add_project_arguments('-DG_DISABLE_ASSERT', '-DG_DISABLE_CHECKS', '-DG_DISABLE_CAST_CHECKS', language: 'c')

if cc.get_id() == 'gcc' or cc.get_id() == 'clang'
  add_project_arguments('-Wno-deprecated-declarations', language: 'c')
endif

giomodulesdir = join_paths(libdir, 'gio', 'modules')

subdir('src')
subdir('include/libfm-archive')
subdir('data')

summary({
  'prefix': prefix,
  'gtk': with_gtk,
  'udisks': have_udisks,
  'exif': have_exif,
  'scheme-handler': have_scheme_handler,
}, section: 'libfm-archive configuration')
