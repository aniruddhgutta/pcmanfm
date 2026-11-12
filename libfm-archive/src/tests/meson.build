executable('fm-path', 'test-fm-path.c',
  include_directories: [top_inc, base_inc, extra_inc, job_inc, config_h_inc],
  dependencies: gio_deps,
  link_with: libfm_archive,
  build_by_default: false,
  install: false,
)

executable('file-search-cli-demo', 'libfm-file-search-cli-demo.c',
  include_directories: [top_inc, base_inc, extra_inc, job_inc, config_h_inc],
  dependencies: gio_deps,
  link_with: libfm_archive,
  build_by_default: false,
  install: false,
)
