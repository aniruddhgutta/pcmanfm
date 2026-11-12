glade_to_ui = find_program(meson.project_source_root() / 'build-aux' / 'glade2ui.sh')
uidir = join_paths(datadir, 'pcmanfm', 'ui')

# about.glade is itself generated (version substitution) from about.glade.in,
# then run through the same comment-stripping sed transform as the other
# .glade -> .ui files.
about_cdata = configuration_data()
about_cdata.set('VERSION', meson.project_version())
about_glade = configure_file(
  input: 'about.glade.in',
  output: 'about.glade',
  configuration: about_cdata,
)
custom_target('about.ui',
  input: about_glade,
  output: 'about.ui',
  command: [glade_to_ui, '@INPUT@', '@OUTPUT@'],
  install: true,
  install_dir: uidir,
)

glade_files = [
  'pref.glade',
  'desktop-pref.glade',
  'autorun.glade',
  'connect.glade',
]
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
