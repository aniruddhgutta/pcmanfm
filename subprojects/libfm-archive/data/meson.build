subdir('ui')

install_data('libfm-archive.xml', install_dir: join_paths(datadir, 'mime', 'packages'))

install_data('libfm.conf', install_dir: join_paths(sysconfdir, 'xdg', 'libfm-archive'))

install_data('archivers.list', 'terminals.list',
  install_dir: join_paths(datadir, 'libfm-archive'))

if have_gtk
  install_data('images/unknown.png', 'images/folder.png',
    install_dir: join_paths(datadir, 'libfm-archive', 'images'))
endif
