#include <gtk/gtk.h>
#include <xapp/xapp.h>

#include "app.h"
#include "packs.h"
#include "themes.h"

#define WINDOW_ICON_NAME "preferences-desktop-theme"

struct _App
{
    GtkWidget       *window;          /* XAppGtkWindow */
    GtkLabel        *status_label;
    GtkFlowBox      *flow;
    GtkComboBoxText *combos[THEME_COUNT];

    GSettings *iface_settings;        /* org.cinnamon.desktop.interface   */
    GSettings *cinnamon_settings;     /* org.cinnamon.theme               */
    GSettings *bg_settings;           /* org.cinnamon.desktop.background  */

    GPtrArray *packs;
    gint       active_pack;           /* index into packs, -1 = custom look */

    /* Suppresses signal handlers while we programmatically change widgets. */
    guint      in_update;
};

/* ---------------------------------------------------------------------- */
/* GSettings helpers                                                       */

static void
read_current_look (App *app, ThemeLook *look)
{
    look->gtk_theme      = g_settings_get_string (app->iface_settings, "gtk-theme");
    look->icon_theme     = g_settings_get_string (app->iface_settings, "icon-theme");
    look->cursor_theme   = g_settings_get_string (app->iface_settings, "cursor-theme");
    look->cinnamon_theme = g_settings_get_string (app->cinnamon_settings, "name");
    look->wallpaper_uri  = g_settings_get_string (app->bg_settings, "picture-uri");
}

/* ---------------------------------------------------------------------- */
/* Keeping the UI in sync                                                  */

static void
sync_flow_selection (App *app)
{
    app->in_update++;

    if (app->active_pack >= 0)
    {
        GtkFlowBoxChild *child = gtk_flow_box_get_child_at_index (app->flow,
                                                                  app->active_pack);
        if (child != NULL && !gtk_flow_box_child_is_selected (child))
            gtk_flow_box_select_child (app->flow, child);
    }
    else
    {
        gtk_flow_box_unselect_all (app->flow);
    }

    app->in_update--;
}

/* Rebuilds one dropdown from the scanned directories and selects @wanted.
 * If @wanted isn't among the found themes, it's appended so the combo can
 * still display whatever GSettings currently holds. */
static void
fill_combo (GtkComboBoxText *combo, ThemeKind kind, const gchar *wanted)
{
    gchar **available = themes_scan (kind);
    gint active = -1;
    gint idx = 0;

    gtk_combo_box_text_remove_all (combo);

    for (gint i = 0; available[i] != NULL; i++, idx++)
    {
        gtk_combo_box_text_append (combo, NULL, available[i]);
        if (g_strcmp0 (available[i], wanted) == 0)
            active = idx;
    }

    if (wanted != NULL && wanted[0] != '\0' && active < 0)
    {
        gtk_combo_box_text_append (combo, NULL, wanted);
        active = idx;
    }

    if (active >= 0)
        gtk_combo_box_set_active (GTK_COMBO_BOX (combo), active);

    g_strfreev (available);
}

static void
sync_combos (App *app, const ThemeLook *look)
{
    app->in_update++;

    fill_combo (app->combos[THEME_GTK],      THEME_GTK,      look->gtk_theme);
    fill_combo (app->combos[THEME_ICONS],    THEME_ICONS,    look->icon_theme);
    fill_combo (app->combos[THEME_CURSORS],  THEME_CURSORS,  look->cursor_theme);
    fill_combo (app->combos[THEME_CINNAMON], THEME_CINNAMON, look->cinnamon_theme);

    app->in_update--;
}

/* Reads the live GSettings state, figures out whether it equals one of the
 * packs, and updates the status bar, card selection and dropdowns. This is
 * the single place where "what's active" is computed. */
static void
update_status (App *app)
{
    ThemeLook look;
    read_current_look (app, &look);

    app->active_pack = -1;
    for (guint i = 0; i < app->packs->len; i++)
    {
        if (pack_matches_look (g_ptr_array_index (app->packs, i), &look))
        {
            app->active_pack = (gint) i;
            break;
        }
    }

    if (app->active_pack >= 0)
    {
        ThemePack *p = g_ptr_array_index (app->packs, app->active_pack);
        gchar *text = g_strdup_printf ("<b>Active pack: %s</b>", p->name);
        gtk_label_set_markup (app->status_label, text);
        g_free (text);
    }
    else
    {
        gchar *text = g_strdup_printf (
            "<b>No pack active.</b> Current: GTK \u201c%s\u201d \u00b7 Icons \u201c%s\u201d \u00b7 "
            "Cursor \u201c%s\u201d \u00b7 Cinnamon \u201c%s\u201d",
            look.gtk_theme ? look.gtk_theme : "?",
            look.icon_theme ? look.icon_theme : "?",
            look.cursor_theme ? look.cursor_theme : "?",
            look.cinnamon_theme ? look.cinnamon_theme : "?");
        gtk_label_set_markup (app->status_label, text);
        g_free (text);
    }

    sync_combos (app, &look);
    sync_flow_selection (app);

    theme_look_free (&look);
}

/* ---------------------------------------------------------------------- */
/* Actions                                                                 */

/* Applies everything the manifest defines, in one action, via the
 * GSettings C API. Keys omitted from the manifest are left untouched. */
static void
apply_pack (App *app, guint index)
{
    ThemePack *p = g_ptr_array_index (app->packs, index);

    if (p->gtk_theme)
        g_settings_set_string (app->iface_settings, "gtk-theme", p->gtk_theme);
    if (p->icon_theme)
        g_settings_set_string (app->iface_settings, "icon-theme", p->icon_theme);
    if (p->cursor_theme)
        g_settings_set_string (app->iface_settings, "cursor-theme", p->cursor_theme);
    if (p->cinnamon_theme)
        g_settings_set_string (app->cinnamon_settings, "name", p->cinnamon_theme);
    if (p->wallpaper_uri)
        g_settings_set_string (app->bg_settings, "picture-uri", p->wallpaper_uri);

    /* Cinnamon watches these keys and applies them live; we just recompute
     * what's active afterwards. */
    update_status (app);
}

/* ---------------------------------------------------------------------- */
/* Signal handlers                                                         */

static void
on_flow_selection_changed (GtkFlowBox *box, App *app)
{
    if (app->in_update)
        return;

    GList *selected = gtk_flow_box_get_selected_children (box);

    if (selected == NULL)
    {
        /* Clicking the already-active card toggles the selection off;
         * snap it back so the selection always mirrors the active pack. */
        sync_flow_selection (app);
        return;
    }

    GtkFlowBoxChild *fb_child = selected->data;
    g_list_free (selected);

    GtkWidget *card = gtk_bin_get_child (GTK_BIN (fb_child));
    gint index = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (card),
                                                     "pack-index"));
    apply_pack (app, (guint) index);
}

static void
on_combo_changed (GtkComboBox *widget, App *app)
{
    if (app->in_update)
        return;

    ThemeKind kind = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (widget), "kind"));
    gchar *value = gtk_combo_box_text_get_active_text (GTK_COMBO_BOX_TEXT (widget));

    if (value == NULL || value[0] == '\0')
    {
        g_free (value);
        return;
    }

    switch (kind)
    {
        case THEME_GTK:
            g_settings_set_string (app->iface_settings, "gtk-theme", value);
            break;
        case THEME_ICONS:
            g_settings_set_string (app->iface_settings, "icon-theme", value);
            break;
        case THEME_CURSORS:
            g_settings_set_string (app->iface_settings, "cursor-theme", value);
            break;
        case THEME_CINNAMON:
            g_settings_set_string (app->cinnamon_settings, "name", value);
            break;
        default:
            break;
    }

    g_free (value);
    update_status (app);
}

/* ---------------------------------------------------------------------- */
/* UI construction                                                         */

static void
load_css (void)
{
    static const gchar *css =
        ".pack-card {"
        "  border: 1px solid alpha(@theme_fg_color, 0.22);"
        "  border-radius: 10px;"
        "}"
        ".pack-card:hover { background-color: alpha(@theme_fg_color, 0.06); }"
        ".pack-card:selected { background-color: alpha(@theme_selected_bg_color, 0.35); }"
        ".pack-title { font-weight: bold; font-size: 105%; }"
        ".pack-sub { font-size: 92%; opacity: 0.8; }";

    GtkCssProvider *provider = gtk_css_provider_new ();
    gtk_css_provider_load_from_data (provider, css, -1, NULL);
    gtk_style_context_add_provider_for_screen (gdk_screen_get_default (),
                                               GTK_STYLE_PROVIDER (provider),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref (provider);
}

static GtkWidget *
create_pack_card (const ThemePack *pack, guint index)
{
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);

    GtkWidget *title = gtk_label_new (pack->name);
    gtk_style_context_add_class (gtk_widget_get_style_context (title), "pack-title");

    gchar *details = g_strdup_printf ("%s\n%s\n%s\n%s",
                                      pack->gtk_theme ? pack->gtk_theme : "\u2013",
                                      pack->icon_theme ? pack->icon_theme : "\u2013",
                                      pack->cursor_theme ? pack->cursor_theme : "\u2013",
                                      pack->cinnamon_theme ? pack->cinnamon_theme : "\u2013");
    GtkWidget *subtitle = gtk_label_new (details);
    gtk_style_context_add_class (gtk_widget_get_style_context (subtitle), "pack-sub");
    g_free (details);

    gtk_container_add (GTK_CONTAINER (box), title);
    gtk_container_add (GTK_CONTAINER (box), subtitle);

    g_object_set_data (G_OBJECT (box), "pack-index", GUINT_TO_POINTER (index));
    gtk_widget_show_all (box);
    return box;
}

static GtkWidget *
create_packs_page (App *app)
{
    GtkWidget *scroller = gtk_scrolled_window_new (NULL, NULL);
    gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scroller),
                                    GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    app->flow = GTK_FLOW_BOX (gtk_flow_box_new ());
    gtk_flow_box_set_selection_mode (app->flow, GTK_SELECTION_SINGLE);
    gtk_flow_box_set_homogeneous (app->flow, TRUE);
    gtk_flow_box_set_min_children_per_line (app->flow, 2);
    gtk_flow_box_set_max_children_per_line (app->flow, 3);
    gtk_flow_box_set_column_spacing (app->flow, 12);
    gtk_flow_box_set_row_spacing (app->flow, 12);
    gtk_container_set_border_width (GTK_CONTAINER (app->flow), 12);

    if (app->packs->len == 0)
    {
        GtkWidget *empty = gtk_label_new (
            "No theme packs found.\n\n"
            "Drop *.conf files into:\n"
            "  /usr/share/myspin-themes/packs   (system)\n"
            "  ~/.config/myspin-themes/packs    (per-user)");
        gtk_widget_set_valign (empty, GTK_ALIGN_CENTER);
        gtk_container_add (GTK_CONTAINER (scroller), empty);
    }
    else
    {
        for (guint i = 0; i < app->packs->len; i++)
        {
            ThemePack *pack = g_ptr_array_index (app->packs, i);
            GtkWidget *card = create_pack_card (pack, i);

            gtk_flow_box_insert (app->flow, card, -1);

            /* Style the selectable FlowBoxChild wrapper, not the inner box,
             * so :hover/:selected work naturally. */
            GtkFlowBoxChild *wrapper =
                gtk_flow_box_get_child_at_index (app->flow, (gint) i);
            gtk_style_context_add_class (gtk_widget_get_style_context (GTK_WIDGET (wrapper)),
                                         "pack-card");
        }

        g_signal_connect (app->flow, "selected-children-changed",
                          G_CALLBACK (on_flow_selection_changed), app);
        gtk_container_add (GTK_CONTAINER (scroller), GTK_WIDGET (app->flow));
    }

    return scroller;
}

static GtkWidget *
create_advanced_page (App *app)
{
    static const struct { ThemeKind kind; const gchar *label; } rows[] = {
        { THEME_GTK,      "GTK theme" },
        { THEME_ICONS,    "Icon theme" },
        { THEME_CURSORS,  "Cursor theme" },
        { THEME_CINNAMON, "Cinnamon theme" },
    };

    GtkWidget *vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_set_border_width (GTK_CONTAINER (vbox), 12);

    GtkWidget *grid = gtk_grid_new ();
    gtk_grid_set_row_spacing (GTK_GRID (grid), 8);
    gtk_grid_set_column_spacing (GTK_GRID (grid), 12);

    for (guint i = 0; i < G_N_ELEMENTS (rows); i++)
    {
        GtkWidget *label = gtk_label_new (rows[i].label);
        gtk_widget_set_halign (label, GTK_ALIGN_END);

        GtkComboBoxText *combo = GTK_COMBO_BOX_TEXT (gtk_combo_box_text_new ());
        g_object_set_data (G_OBJECT (combo), "kind", GINT_TO_POINTER (rows[i].kind));

        app->combos[rows[i].kind] = combo;

        gtk_grid_attach (GTK_GRID (grid), label, 0, i, 1, 1);
        gtk_grid_attach (GTK_GRID (grid), GTK_WIDGET (combo), 1, i, 1, 1);

        /* Combos are filled by update_status(); connect afterwards so the
         * initial population doesn't trigger spurious writes. */
        g_signal_connect (combo, "changed",
                          G_CALLBACK (on_combo_changed), app);
    }

    GtkWidget *hint = gtk_label_new (
        "Changes apply immediately.\n"
        "Note: on Wayland, a changed cursor theme usually appears only in newly\n"
        "started applications \u2014 log out and back in for it everywhere.");
    gtk_label_set_line_wrap (GTK_LABEL (hint), TRUE);
    gtk_widget_set_halign (hint, GTK_ALIGN_START);
    gtk_widget_set_valign (hint, GTK_ALIGN_START);
    gtk_widget_set_margin_top (hint, 18);
    gtk_style_context_add_class (gtk_widget_get_style_context (hint), "dim-label");

    gtk_box_pack_start (GTK_BOX (vbox), grid, FALSE, FALSE, 0);
    gtk_box_pack_start (GTK_BOX (vbox), hint, FALSE, FALSE, 0);
    return vbox;
}

/* ---------------------------------------------------------------------- */
/* Lifecycle                                                               */

App *
app_new (void)
{
    App *app = g_new0 (App, 1);
    app->active_pack = -1;
    app->packs = packs_load_all ();

    app->iface_settings    = g_settings_new ("org.cinnamon.desktop.interface");
    app->cinnamon_settings = g_settings_new ("org.cinnamon.theme");
    app->bg_settings       = g_settings_new ("org.cinnamon.desktop.background");

    load_css ();

    GtkWidget *win = xapp_gtk_window_new ();
    app->window = win;

    gtk_window_set_default_size (GTK_WINDOW (win), 720, 520);
    xapp_gtk_window_set_icon_name (XAPP_GTK_WINDOW (win), WINDOW_ICON_NAME);

    GtkHeaderBar *header = GTK_HEADER_BAR (gtk_header_bar_new ());
    gtk_header_bar_set_title (header, "MySpin Themes");
    gtk_header_bar_set_subtitle (header, "LMDE 7 \u00b7 Cinnamon");
    gtk_header_bar_set_show_close_button (header, TRUE);
    gtk_window_set_titlebar (GTK_WINDOW (win), GTK_WIDGET (header));

    GtkWidget *vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add (GTK_CONTAINER (win), vbox);

    /* Status bar: shows the active pack or the current combination. */
    GtkWidget *info = gtk_info_bar_new ();
    gtk_info_bar_set_message_type (GTK_INFO_BAR (info), GTK_MESSAGE_INFO);
    gtk_info_bar_set_show_close_button (GTK_INFO_BAR (info), FALSE);

    app->status_label = GTK_LABEL (gtk_label_new (NULL));
    gtk_label_set_xalign (app->status_label, 0.0);
    gtk_widget_set_margin_start (GTK_WIDGET (app->status_label), 6);
    gtk_widget_set_margin_end (GTK_WIDGET (app->status_label), 6);
    gtk_widget_set_margin_top (GTK_WIDGET (app->status_label), 4);
    gtk_widget_set_margin_bottom (GTK_WIDGET (app->status_label), 4);

    GtkWidget *info_area = gtk_info_bar_get_content_area (GTK_INFO_BAR (info));
    gtk_container_add (GTK_CONTAINER (info_area), GTK_WIDGET (app->status_label));
    gtk_box_pack_start (GTK_BOX (vbox), info, FALSE, FALSE, 0);

    GtkWidget *notebook = gtk_notebook_new ();
    gtk_notebook_append_page (GTK_NOTEBOOK (notebook),
                              create_packs_page (app),
                              gtk_label_new ("Packs"));
    gtk_notebook_append_page (GTK_NOTEBOOK (notebook),
                              create_advanced_page (app),
                              gtk_label_new ("Advanced"));
    gtk_box_pack_start (GTK_BOX (vbox), notebook, TRUE, TRUE, 0);

    g_signal_connect (win, "destroy", G_CALLBACK (gtk_main_quit), NULL);

    /* Populates the status bar, card selection and dropdowns from the
     * current GSettings values. */
    update_status (app);

    g_print ("Loaded %u theme pack(s).\n", app->packs->len);
    return app;
}

void
app_run (App *app)
{
    gtk_widget_show_all (app->window);
    gtk_main ();
}

void
app_free (App *app)
{
    if (app == NULL)
        return;

    packs_free (app->packs);
    g_object_unref (app->iface_settings);
    g_object_unref (app->cinnamon_settings);
    g_object_unref (app->bg_settings);
    g_free (app);
}
