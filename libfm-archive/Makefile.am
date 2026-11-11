include $(top_srcdir)/Makefile.decl

NULL=

DIST_SUBDIRS = src po data

# a little trick against gtk-doc is here
SUBDIRS_DOCS = docs

EXTRA_DIST_DOCS = \
	gtk-doc.make \
	docs/Makefile.am \
	docs/Makefile.in \
	docs/reference/Makefile.am \
	docs/reference/Makefile.in \
	docs/reference/libfm/Makefile.am \
	docs/reference/libfm/Makefile.in \
	docs/reference/libfm/libfm-docs.xml \
	docs/reference/libfm/libfm-sections.txt \
	docs/reference/libfm/version.xml.in

pkgconfigdir = $(libdir)/pkgconfig
pkgconfig_DATA = libfm-archive-extra.pc

if EXTRALIB_ONLY
SUBDIRS = src
else
SUBDIRS = $(DIST_SUBDIRS)

EXTRA_DIST += \
	libfm-archive.pc.in \
	libfm-archive-extra.pc.in \
	libfm-archive-gtk.pc.in \
	libfm-archive-gtk3.pc.in \
	po/libfm.pot \
	$(NULL)

if ENABLE_GTK_DOC
DIST_SUBDIRS += $(SUBDIRS_DOCS)
SUBDIRS += $(SUBDIRS_DOCS)
else
EXTRA_DIST += $(EXTRA_DIST_DOCS)
endif

pkgconfig_DATA += \
	libfm-archive.pc \
	@LIBFM_GTK_PC@ \
	$(NULL)
endif

DISTCHECK_CONFIGURE_FLAGS=--enable-gtk-doc
