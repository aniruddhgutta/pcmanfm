glade_to_ui = find_program(meson.project_source_root() / 'build-aux' / 'glade2ui.sh')

glade_files = [
  'file-prop.glade',
  'progress.glade',
  'ask-rename.glade',
  'app-chooser.glade',
  'preferred-apps.glade',
  'exec-file.glade',
  'filesearch.glade',
]

if have_gtk
  uidir = join_paths(datadir, 'libfm-archive', 'ui')
  foreach g : glade_files
    out = fs.stem(g) + '.ui'
    custom_target(out,
      input: g,
      output: out,
      command: [glade_to_ui, '@INPUT@', '@OUTPUT@'],
      install: true,
      install_dir: uidir,
    )
  endforeach
  install_data('choose-icon.ui', install_dir: uidir)
endif
