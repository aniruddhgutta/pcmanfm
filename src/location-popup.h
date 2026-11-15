/*
 *      location-popup.h
 *
 *      A zoxide-style replacement for Ctrl+L's old "focus the inline
 *      path entry" behavior: a small floating window, centered over
 *      the main window, where typing live-filters a frecency-ranked
 *      list of directories you've actually visited (most
 *      recently/frequently first), not just whatever's under the
 *      cursor right now. Enter jumps to the top (or selected) match,
 *      or to the typed path itself if nothing matches; Escape closes
 *      it with no navigation.
 */
#ifndef LOCATION_POPUP_H
#define LOCATION_POPUP_H

#include "main-win.h"

G_BEGIN_DECLS

/* Opens the floating location popup, centered over @win. */
void location_popup_show(FmMainWin* win);

/* Records a visit to @path in the on-disk frecency list the popup
 * ranks its matches by. Called once per real chdir (see
 * on_tab_page_chdir() in main-win.c), not on every keystroke. */
void location_popup_record_visit(FmPath* path);

G_END_DECLS

#endif /* LOCATION_POPUP_H */
