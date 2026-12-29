# the installed header layout, in the build tree, for <libfm-archive/...>
foreach h : libfm_includes + libfm_extra_includes + libfm_gtk_includes
  fs.copyfile(h)
endforeach

inc = include_directories('..', '../../src')
meson.override_dependency('libfm-archive', declare_dependency(
  dependencies: [libfm_archive_dep, menu_cache_dep],
  include_directories: inc,
  sources: [fm_marshal_h, fm_version_h],
))
meson.override_dependency('libfm-archive-gtk3', declare_dependency(
  dependencies: libfm_archive_gtk_dep,
  include_directories: inc,
  sources: fm_gtk_marshal_h,
))
