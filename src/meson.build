pcmanfm_sources = files(
  'pcmanfm.c',
  'app-config.c',
  'kdl-mini.c',
  'location-popup.c',
  'main-win.c',
  'tab-page.c',
  'volume-manager.c',
  'pref.c',
  'single-inst.c',
  'connect-server.c',
)

pcmanfm_cflags = [
  '-DHAVE_CONFIG_H',
  '-DPACKAGE_DATA_DIR="' + join_paths(datadir, 'pcmanfm') + '"',
  '-DPACKAGE_UI_DIR="' + join_paths(datadir, 'pcmanfm', 'ui') + '"',
  '-DPACKAGE_MODULES_DIR="' + join_paths(libdir, 'pcmanfm') + '"',
  '-DPACKAGE_LOCALE_DIR="' + join_paths(prefix, get_option('localedir')) + '"',
]

m_dep = cc.find_library('m', required: false)

executable('pcmanfm', pcmanfm_sources,
  c_args: pcmanfm_cflags,
  include_directories: [config_h_inc],
  dependencies: [m_dep] + fm_deps,
  install: true,
  install_rpath: libdir,
)

install_headers('pcmanfm-modules.h')

# autotools' install-exec-local: prepare the empty modules directory
install_emptydir(join_paths(libdir, 'pcmanfm'))
