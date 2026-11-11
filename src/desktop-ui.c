static const char desktop_menu_xml[]=
"<popup>"
  "<placeholder name='CustomCommonOps'>"
    "<menuitem action='DeskPref'/>"
  "</placeholder>"
"</popup>";

static const GtkActionEntry desktop_actions[]=
{
    {"DeskPref", GTK_STOCK_PROPERTIES, N_("Desktop Preferences"), "", NULL, G_CALLBACK(fm_desktop_preference)}
};

static const char folder_menu_xml[]=
"<popup>"
  "<placeholder name='ph1'>"
    "<menuitem action='NewTab'/>"
    "<menuitem action='NewWin'/>"
    "<menuitem action='Term'/>"
  "</placeholder>"
"</popup>";

static const GtkActionEntry folder_menu_actions[]=
{
    {"NewTab", "tab-new", N_("Open in New Ta_b"), NULL, NULL, G_CALLBACK(on_open_in_new_tab)},
    {"NewWin", GTK_STOCK_NEW, N_("Open in New Win_dow"), NULL, NULL, G_CALLBACK(on_open_in_new_win)},
    {"Search", GTK_STOCK_FIND, NULL, NULL, NULL, NULL},
    {"Term", "utilities-terminal", N_("Open in Termina_l"), NULL, NULL, G_CALLBACK(on_open_folder_in_terminal)}
};

#if FM_CHECK_VERSION(1, 2, 0)
static const char extra_item_menu_xml[]=
"<popup>"
  "<placeholder name='ph2'>"
    "<separator/>"
    "<menuitem action='Disable'/>"
  "</placeholder>"
"</popup>";

static const GtkActionEntry extra_item_menu_actions[]=
{
    {"Disable", NULL, N_("_Remove from Desktop"), NULL, NULL, G_CALLBACK(on_disable)}
};
#endif

static const char desktop_icon_menu_xml[]=
"<popup>"
  "<placeholder name='ph2'>"
    "<separator/>"
    "<menuitem action='Fix'/>"
    "<menuitem action='Snap'/>"
  "</placeholder>"
"</popup>";

static GtkToggleActionEntry desktop_icon_toggle_actions[]=
{
    {"Fix", NULL, N_("Stic_k to Current Position"), NULL, NULL, G_CALLBACK(on_fix_pos), FALSE}
};

static const GtkActionEntry desktop_icon_actions[]=
{
    {"Snap", NULL, N_("Snap to _Grid"), NULL, NULL, G_CALLBACK(on_snap_to_grid)}
};
