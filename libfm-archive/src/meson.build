genmarshal = find_program('glib-genmarshal')

# Both marshal headers are public (fm.h/fm-gtk.h #include them directly),
# and were installed as part of LIBFM_INCLUDES/LIBFM_GTK_INCLUDES in the
# original autotools build -- install them the same way here.
fm_marshal = gnome.genmarshal('fm-marshal',
  sources: 'base/fm-marshal.list',
  prefix: 'fm_marshal',
  install_header: true,
  install_dir: pkgincludedir,
)
fm_marshal_c = fm_marshal[0]
fm_marshal_h = fm_marshal[1]

fm_gtk_marshal = gnome.genmarshal('fm-gtk-marshal',
  sources: 'gtk/fm-gtk-marshal.list',
  prefix: 'fm_marshal',
  install_header: true,
  install_dir: pkgincludedir,
)
fm_gtk_marshal_c = fm_gtk_marshal[0]
fm_gtk_marshal_h = fm_gtk_marshal[1]

fm_version_h = configure_file(
  input: 'fm-version.h.in',
  output: 'fm-version.h',
  configuration: {
    'FM_VERSION_MAJOR': 1,
    'FM_VERSION_MINOR': 4,
    'FM_VERSION_MICRO': 1,
  },
)

base_inc = include_directories('base')
job_inc = include_directories('job')
gtk_inc = include_directories('gtk')
extra_inc = include_directories('extra')
top_inc = include_directories('.')

common_cppflags = [
  '-DPACKAGE_LOCALE_DIR="' + localedir + '"',
]

glib_compat_sources = files('glib-compat.c', 'glib-compat.h')
gtk_compat_sources = glib_compat_sources + files('gtk-compat.c', 'gtk-compat.h')

udisks_sources = []
if have_udisks
  udisks_sources = files(
    'udisks/fm-udisks.c',
    'udisks/g-udisks-volume-monitor.c',
    'udisks/g-udisks-device.c',
    'udisks/g-udisks-volume.c',
    'udisks/g-udisks-drive.c',
    'udisks/g-udisks-mount.c',
    'udisks/dbus-utils.c',
  )
endif

base_sources = files(
  'base/fm-action.c',
  'base/fm-app-info.c',
  'base/fm-archiver.c',
  'base/fm-archiver-native.c',
  'base/fm-vfs-archive.c',
  'base/fm-bookmarks.c',
  'base/fm-config.c',
  'base/fm-dummy-monitor.c',
  'base/fm-file.c',
  'base/fm-file-info.c',
  'base/fm-file-launcher.c',
  'base/fm-folder.c',
  'base/fm-folder-config.c',
  'base/fm-icon.c',
  'base/fm-list.c',
  'base/fm-mime-type.c',
  'base/fm-module.c',
  'base/fm-monitor.c',
  'base/fm-nav-history.c',
  'base/fm-path.c',
  'base/fm-templates.c',
  'base/fm-terminal.c',
  'base/fm-thumbnail-loader.c',
  'base/fm-thumbnailer.c',
  'base/fm-utils.c',
)

job_sources = files(
  'job/fm-deep-count-job.c',
  'job/fm-dir-list-job.c',
  'job/fm-file-info-job.c',
  'job/fm-file-ops-job.c',
  'job/fm-file-ops-job-change-attr.c',
  'job/fm-file-ops-job-delete.c',
  'job/fm-file-ops-job-xfer.c',
  'job/fm-job.c',
  'job/fm-simple-job.c',
)

libfm_sources = files('fm.c') + glib_compat_sources + base_sources + job_sources + \
  udisks_sources + [fm_marshal_c, fm_marshal_h, fm_version_h]

libfm_extra_sources = files('extra/fm-xml-file.c', 'extra/fm-xml-file.h') + [fm_version_h]

exo_sources = files(
  'gtk/exo/exo-icon-view.c',
  'gtk/exo/exo-private.c',
  'gtk/exo/exo-tree-view.c',
  'gtk/exo/exo-marshal.c',
  'gtk/exo/exo-string.c',
)

libfm_gtk_sources = files('fm-gtk.c') + gtk_compat_sources + exo_sources + files(
  'gtk/fm-app-chooser-combo-box.c',
  'gtk/fm-app-chooser-dlg.c',
  'gtk/fm-app-menu-view.c',
  'gtk/fm-cell-renderer-pixbuf.c',
  'gtk/fm-cell-renderer-text.c',
  'gtk/fm-clipboard.c',
  'gtk/fm-dir-tree-model.c',
  'gtk/fm-dir-tree-view.c',
  'gtk/fm-dnd-auto-scroll.c',
  'gtk/fm-dnd-dest.c',
  'gtk/fm-dnd-src.c',
  'gtk/fm-file-menu.c',
  'gtk/fm-file-properties.c',
  'gtk/fm-folder-model.c',
  'gtk/fm-folder-view.c',
  'gtk/fm-gtk-file-launcher.c',
  'gtk/fm-gtk-utils.c',
  'gtk/fm-icon-pixbuf.c',
  'gtk/fm-menu-tool-item.c',
  'gtk/fm-path-bar.c',
  'gtk/fm-path-entry.c',
  'gtk/fm-places-model.c',
  'gtk/fm-places-view.c',
  'gtk/fm-progress-dlg.c',
  'gtk/fm-side-pane.c',
  'gtk/fm-standard-view.c',
  'gtk/fm-tab-label.c',
  'gtk/fm-thumbnail.c',
) + [fm_gtk_marshal_c, fm_gtk_marshal_h]

# ---------------------------------------------------------------------------
# libfm-archive-extra
# ---------------------------------------------------------------------------
libfm_archive_extra = shared_library('fm-archive-extra', libfm_extra_sources,
  include_directories: [extra_inc, top_inc, config_h_inc],
  c_args: common_cppflags + ['-I' + meson.current_source_dir() / 'extra'],
  dependencies: gio_deps,
  soversion: '4',
  version: '4.1.2',
  install: true,
)
libfm_archive_extra_dep = declare_dependency(
  link_with: libfm_archive_extra,
  include_directories: [top_inc],
  dependencies: gio_deps,
)

pkgconfig.generate(libfm_archive_extra,
  name: 'libfm-archive-extra',
  filebase: 'libfm-archive-extra',
  description: 'extra library for libfm-archive (no gio dependency)',
  version: meson.project_version(),
  subdirs: pkg_name + '-' + fmlibver,
)

# ---------------------------------------------------------------------------
# libfm-archive
# ---------------------------------------------------------------------------
libfm_archive_cflags = common_cppflags + [
  '-DPACKAGE_DATA_DIR="' + join_paths(datadir, pkg_name) + '"',
  '-DPACKAGE_MODULES_DIR="' + join_paths(libdir, pkg_name, 'modules') + '"',
]

libfm_archive_deps = gio_deps + [menu_cache_dep, libarchive_dep, m_dep, dl_dep]
if have_udisks
  libfm_archive_deps += dbus_dep
endif
if have_exif
  libfm_archive_deps += exif_dep
endif
if intl_dep.found()
  libfm_archive_deps += intl_dep
endif

libfm_archive = shared_library('fm-archive', libfm_sources,
  include_directories: [base_inc, job_inc, top_inc, config_h_inc],
  c_args: libfm_archive_cflags,
  dependencies: libfm_archive_deps,
  soversion: '4',
  version: '4.1.2',
  install: true,
)
libfm_archive_dep = declare_dependency(
  link_with: libfm_archive,
  include_directories: [top_inc],
  dependencies: gio_deps,
)

pkgconfig.generate(libfm_archive,
  name: 'libfm-archive',
  filebase: 'libfm-archive',
  description: 'VFS and UI-model library for file manager implementation',
  version: meson.project_version(),
  requires: ['gio-2.0', 'gio-unix-2.0', 'gthread-2.0'],
  subdirs: pkg_name + '-' + fmlibver,
)

# ---------------------------------------------------------------------------
# libfm-archive-gtk3 (or -gtk for gtk2)
# ---------------------------------------------------------------------------
libfm_archive_gtk = disabler()
libfm_archive_gtk_dep = disabler()
if have_gtk
  libfm_gtk_cflags = [
    '-DPACKAGE_UI_DIR="' + join_paths(datadir, pkg_name, 'ui') + '"',
    '-DPACKAGE_THEME_DIR="' + join_paths(datadir, pkg_name, 'images') + '"',
  ]
  gtk_lib_name = with_gtk == '3' ? 'fm-archive-gtk3' : 'fm-archive-gtk'
  gtk_pc_name = with_gtk == '3' ? 'libfm-archive-gtk3' : 'libfm-archive-gtk'

  libfm_archive_gtk = shared_library(gtk_lib_name, libfm_gtk_sources,
    include_directories: [gtk_inc, base_inc, job_inc, top_inc, config_h_inc],
    c_args: libfm_gtk_cflags,
    dependencies: [gtk_dep, pango_dep, cairo_dep, menu_cache_dep, m_dep] + gio_deps,
    link_with: libfm_archive,
    soversion: '4',
    version: '4.1.2',
    install: true,
  )
  libfm_archive_gtk_dep = declare_dependency(
    link_with: [libfm_archive_gtk, libfm_archive],
    include_directories: [gtk_inc, top_inc],
    dependencies: [gtk_dep] + gio_deps,
  )

  pkgconfig.generate(libfm_archive_gtk,
    name: gtk_pc_name,
    filebase: gtk_pc_name,
    description: 'GTK+ widgets library for file manager implementation',
    version: meson.project_version(),
    requires: ['libfm-archive', with_gtk == '3' ? 'gtk+-3.0' : 'gtk+-2.0'],
    subdirs: pkg_name + '-' + fmlibver,
  )
endif

# ---------------------------------------------------------------------------
# headers
# ---------------------------------------------------------------------------
libfm_includes = files(
  'fm.h', 'fm-seal.h',
  'base/fm-action.h', 'base/fm-app-info.h', 'base/fm-archiver.h',
  'base/fm-vfs-archive.h', 'base/fm-bookmarks.h', 'base/fm-config.h',
  'base/fm-dummy-monitor.h', 'base/fm-file.h', 'base/fm-file-info.h',
  'base/fm-file-launcher.h', 'base/fm-folder.h', 'base/fm-folder-config.h',
  'base/fm-icon.h', 'base/fm-list.h', 'base/fm-mime-type.h',
  'base/fm-module.h', 'base/fm-monitor.h', 'base/fm-nav-history.h',
  'base/fm-path.h', 'base/fm-templates.h', 'base/fm-terminal.h',
  'base/fm-thumbnail-loader.h', 'base/fm-thumbnailer.h', 'base/fm-utils.h',
  'job/fm-deep-count-job.h', 'job/fm-dir-list-job.h', 'job/fm-file-info-job.h',
  'job/fm-file-ops-job.h', 'job/fm-file-ops-job-change-attr.h',
  'job/fm-file-ops-job-delete.h', 'job/fm-file-ops-job-xfer.h',
  'job/fm-job.h', 'job/fm-simple-job.h',
)
install_data(libfm_includes, install_dir: pkgincludedir)
# fm-marshal.h/fm-gtk-marshal.h are internal generated headers, never
# installed by the original autotools build either (not part of
# LIBFM_INCLUDES/LIBFM_GTK_INCLUDES there) -- intentionally not installed.

libfm_extra_includes = files('fm-extra.h', 'extra/fm-xml-file.h')
install_data(libfm_extra_includes, install_dir: pkgincludedir)
install_headers(fm_version_h, install_dir: pkgincludedir)

if have_gtk
  libfm_gtk_includes = files(
    'fm-gtk.h',
    'gtk/fm-app-chooser-combo-box.h', 'gtk/fm-app-chooser-dlg.h',
    'gtk/fm-app-menu-view.h', 'gtk/fm-cell-renderer-pixbuf.h',
    'gtk/fm-cell-renderer-text.h', 'gtk/fm-clipboard.h',
    'gtk/fm-dir-tree-model.h', 'gtk/fm-dir-tree-view.h',
    'gtk/fm-dnd-auto-scroll.h', 'gtk/fm-dnd-dest.h', 'gtk/fm-dnd-src.h',
    'gtk/fm-file-menu.h', 'gtk/fm-file-properties.h', 'gtk/fm-folder-model.h',
    'gtk/fm-folder-view.h', 'gtk/fm-gtk-file-launcher.h', 'gtk/fm-gtk-utils.h',
    'gtk/fm-icon-pixbuf.h', 'gtk/fm-menu-tool-item.h', 'gtk/fm-path-bar.h',
    'gtk/fm-path-entry.h', 'gtk/fm-places-model.h', 'gtk/fm-places-view.h',
    'gtk/fm-progress-dlg.h', 'gtk/fm-side-pane.h', 'gtk/fm-sortable.h',
    'gtk/fm-standard-view.h', 'gtk/fm-tab-label.h', 'gtk/fm-thumbnail.h',
  )
  install_data(libfm_gtk_includes, install_dir: pkgincludedir)
endif

# symlink $includedir/libfm-archive -> libfm-archive-1.0 (install-data-local in autotools)
meson.add_install_script('sh', '-c',
  'ln -sfn ' + pkg_name + '-' + fmlibver + ' "$MESON_INSTALL_DESTDIR_PREFIX"/' + get_option('includedir') + '/' + pkg_name)

subdir('modules')

# ---------------------------------------------------------------------------
# libfm-pref-apps / lxshortcut
# ---------------------------------------------------------------------------
if have_gtk
  pref_apps_cflags = [
    '-DPACKAGE_UI_DIR="' + join_paths(datadir, pkg_name, 'ui') + '"',
  ] + common_cppflags

  executable('libfm-pref-apps',
    gtk_compat_sources + files('tools/libfm-pref-apps.c'),
    include_directories: [gtk_inc, base_inc, job_inc, top_inc, config_h_inc],
    c_args: pref_apps_cflags,
    dependencies: [gtk_dep, menu_cache_dep, m_dep] + gio_deps,
    link_with: [libfm_archive, libfm_archive_gtk],
    install: true,
  )

  executable('lxshortcut',
    files('tools/lxshortcut.c'),
    include_directories: [gtk_inc, base_inc, job_inc, top_inc, config_h_inc],
    c_args: common_cppflags,
    dependencies: [gtk_dep, m_dep] + gio_deps,
    link_with: [libfm_archive, libfm_archive_gtk],
    install: true,
  )
endif

subdir('tests')
