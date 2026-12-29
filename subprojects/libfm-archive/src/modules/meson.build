modulesdir = join_paths(libdir, pkg_name, 'modules')

module_cflags_common = [
  '-I' + meson.current_source_dir() / '..',
  '-I' + meson.current_source_dir() / '..' / 'base',
  '-I' + meson.current_source_dir() / '..' / 'job',
]

shared_module('vfs-menu', 'vfs-menu.c',
  c_args: module_cflags_common + ['-I' + meson.current_source_dir() / '..' / 'extra'],
  include_directories: [top_inc, base_inc, job_inc, extra_inc, config_h_inc],
  dependencies: gio_deps + [menu_cache_dep],
  link_with: [libfm_archive, libfm_archive_extra],
  install: true,
  install_dir: modulesdir,
  name_prefix: '',
)

shared_module('vfs-search', 'vfs-search.c',
  c_args: module_cflags_common,
  include_directories: [top_inc, base_inc, job_inc, config_h_inc],
  dependencies: gio_deps,
  link_with: libfm_archive,
  install: true,
  install_dir: modulesdir,
  name_prefix: '',
)

if have_gtk
  gtk_module_cflags = module_cflags_common + ['-I' + meson.current_source_dir() / '..' / 'gtk']

  shared_module('gtk-fileprop-x-desktop', 'gtk-fileprop-x-desktop.c',
    c_args: gtk_module_cflags,
    include_directories: [top_inc, base_inc, job_inc, gtk_inc, config_h_inc],
    dependencies: gio_deps + [gtk_dep],
    link_with: [libfm_archive, libfm_archive_gtk],
    install: true,
    install_dir: modulesdir,
  name_prefix: '',
  )

  shared_module('gtk-fileprop-x-shortcut', 'gtk-fileprop-x-shortcut.c',
    c_args: gtk_module_cflags,
    include_directories: [top_inc, base_inc, job_inc, gtk_inc, config_h_inc],
    dependencies: gio_deps + [gtk_dep],
    link_with: [libfm_archive, libfm_archive_gtk],
    install: true,
    install_dir: modulesdir,
  name_prefix: '',
  )

  shared_module('gtk-menu-actions', 'gtk-menu-actions.c',
    c_args: gtk_module_cflags + ['-I' + meson.current_source_dir() / '..' / 'actions'],
    include_directories: [top_inc, base_inc, job_inc, gtk_inc, config_h_inc],
    dependencies: gio_deps + [gtk_dep],
    link_with: [libfm_archive, libfm_archive_gtk],
    install: true,
    install_dir: modulesdir,
  name_prefix: '',
  )

  shared_module('gtk-menu-trash', 'gtk-menu-trash.c',
    c_args: gtk_module_cflags,
    include_directories: [top_inc, base_inc, job_inc, gtk_inc, config_h_inc],
    dependencies: gio_deps + [gtk_dep],
    link_with: [libfm_archive, libfm_archive_gtk],
    install: true,
    install_dir: modulesdir,
  name_prefix: '',
  )
endif
