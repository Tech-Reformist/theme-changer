#ifndef MYSPIN_PACKS_H
#define MYSPIN_PACKS_H

#include <glib.h>

G_BEGIN_DECLS

/* The current desktop look, as read back from GSettings.
 * Also used to decide whether a pack is currently active. */
typedef struct {
    gchar *gtk_theme;
    gchar *icon_theme;
    gchar *cursor_theme;
    gchar *cinnamon_theme;
    gchar *wallpaper_uri;       /* file:// URI */
} ThemeLook;

typedef struct {
    gchar *name;                /* display name (falls back to file basename) */
    gchar *path;                /* absolute path of the .conf file */

    /* A key left out of the manifest stays NULL: applying the pack leaves
     * that setting untouched, and it's ignored when checking "is active". */
    gchar *gtk_theme;
    gchar *icon_theme;
    gchar *cursor_theme;
    gchar *cinnamon_theme;
    gchar *wallpaper_uri;       /* normalized to a file:// URI */
} ThemePack;

/*
 * Loads every *.conf pack from /usr/share/myspin-themes/packs and from
 * ~/.config/myspin-themes/packs (a user file with the same basename
 * replaces the system one). Sorted by file name.
 */
GPtrArray *packs_load_all       (void);
void       packs_free           (GPtrArray *packs);
void       pack_free            (ThemePack *pack);
void       theme_look_free      (ThemeLook *look);

/* TRUE if @look corresponds to @pack (fields the pack doesn't set count as matching). */
gboolean   pack_matches_look    (const ThemePack *pack, const ThemeLook *look);

G_END_DECLS

#endif /* MYSPIN_PACKS_H */
