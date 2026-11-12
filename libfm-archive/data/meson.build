subdir('ui')

if have_gtk
  man_cdata = configuration_data()
  man_cdata.set('PACKAGE', pkg_name)
  man_cdata.set('VERSION', meson.project_version())
  foreach m : ['libfm-pref-apps.1', 'lxshortcut.1']
    install_man(configure_file(
      input: m + '.in',
      output: m,
      configuration: man_cdata,
    ))
  endforeach
endif

install_data('libfm-archive.xml', install_dir: join_paths(datadir, 'mime', 'packages'))

install_data('libfm.conf', install_dir: join_paths(sysconfdir, 'xdg', 'libfm-archive'))

install_data('archivers.list', 'terminals.list',
  install_dir: join_paths(datadir, 'libfm-archive'))

if have_gtk
  install_data('images/unknown.png', 'images/folder.png',
    install_dir: join_paths(datadir, 'libfm-archive', 'images'))

  foreach d : ['libfm-pref-apps.desktop.in', 'lxshortcut.desktop.in']
    i18n.merge_file(
      input: d,
      output: fs.stem(d),
      type: 'desktop',
      po_dir: meson.project_source_root() / 'po',
      install: true,
      install_dir: join_paths(datadir, 'applications'),
    )
  endforeach
endif
