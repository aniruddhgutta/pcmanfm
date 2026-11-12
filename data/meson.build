subdir('ui')

man_cdata = configuration_data()
man_cdata.set('PACKAGE', meson.project_name())
man_cdata.set('VERSION', meson.project_version())
install_man(configure_file(
  input: 'pcmanfm.1.in',
  output: 'pcmanfm.1',
  configuration: man_cdata,
))

foreach d : ['pcmanfm.desktop.in', 'pcmanfm-desktop-pref.desktop.in']
  i18n.merge_file(
    input: d,
    output: fs.stem(d),
    type: 'desktop',
    po_dir: meson.project_source_root() / 'po',
    install: true,
    install_dir: join_paths(datadir, 'applications'),
  )
endforeach

install_data('pcmanfm.conf',
  install_dir: join_paths(sysconfdir, 'xdg', 'pcmanfm', 'default'))
