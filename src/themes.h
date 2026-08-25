#ifndef MYSPIN_THEMES_H
#define MYSPIN_THEMES_H

#include <glib.h>

typedef enum {
    THEME_GTK,
    THEME_ICONS,
    THEME_CURSORS,
    THEME_CINNAMON,
    THEME_COUNT
} ThemeKind;

/*
 * Returns a freshly allocated, NULL-terminated, sorted array of theme names
 * found in the standard directories for @kind. Free with g_strfreev().
 */
gchar **themes_scan (ThemeKind kind);

#endif /* MYSPIN_THEMES_H */
