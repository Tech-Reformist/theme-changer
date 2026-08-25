#include <string.h>

#include "themes.h"

/* Same search paths cinnamon-settings uses for each category. */
static void
scan_base (GPtrArray *out, GHashTable *seen,
           const gchar *base, const gchar *const any_of[], gsize n_any)
{
    GDir *dir = g_dir_open (base, 0, NULL);
    const gchar *name;

    if (dir == NULL)
        return;                     /* directory simply doesn't exist */

    while ((name = g_dir_read_name (dir)) != NULL)
    {
        gchar *path;
        gboolean usable;

        if (name[0] == '.')
            continue;

        path = g_build_filename (base, name, NULL);
        usable = g_file_test (path, G_FILE_TEST_IS_DIR);

        /* If any_of[] is non-empty, the subdirectory must contain at least
         * one of those children to qualify (e.g. a GTK theme must ship a
         * gtk-3.0/ or gtk-4.0/ directory). Empty any_of -> accept all. */
        for (gsize i = 0; usable && i < n_any; i++)
        {
            gchar *sub = g_build_filename (path, any_of[i], NULL);
            usable = g_file_test (sub, G_FILE_TEST_IS_DIR);
            g_free (sub);
        }

        if (usable && !g_hash_table_contains (seen, name))
        {
            g_hash_table_add (seen, g_strdup (name));
            g_ptr_array_add (out, g_strdup (name));
        }

        g_free (path);
    }

    g_dir_close (dir);
}

static gint
cmp_names (gconstpointer a, gconstpointer b)
{
    return strcmp (*(const gchar *const *) a, *(const gchar *const *) b);
}

gchar **
themes_scan (ThemeKind kind)
{
    static const gchar *const gtk_any[]      = { "gtk-3.0", "gtk-4.0" };
    static const gchar *const cursors_any[]  = { "cursors" };
    static const gchar *const cinnamon_any[] = { "cinnamon" };

    GPtrArray *bases = g_ptr_array_new_with_free_func (g_free);
    GPtrArray *names = g_ptr_array_new_with_free_func (g_free);
    GHashTable *seen = g_hash_table_new_full (g_str_hash, g_str_equal,
                                              g_free, NULL);
    const gchar *const *any_of = NULL;
    gsize n_any = 0;

    switch (kind)
    {
        case THEME_GTK:
            g_ptr_array_add (bases, g_strdup ("/usr/share/themes"));
            g_ptr_array_add (bases, g_build_filename (g_get_home_dir (), ".local/share/themes", NULL));
            g_ptr_array_add (bases, g_build_filename (g_get_home_dir (), ".themes", NULL));
            any_of = gtk_any;
            n_any = G_N_ELEMENTS (gtk_any);
            break;

        case THEME_ICONS:
        case THEME_CURSORS:
            g_ptr_array_add (bases, g_strdup ("/usr/share/icons"));
            g_ptr_array_add (bases, g_build_filename (g_get_home_dir (), ".local/share/icons", NULL));
            g_ptr_array_add (bases, g_build_filename (g_get_home_dir (), ".icons", NULL));
            if (kind == THEME_CURSORS)
            {
                any_of = cursors_any;
                n_any = 1;
            }
            break;

        case THEME_CINNAMON:
            g_ptr_array_add (bases, g_strdup ("/usr/share/cinnamon/themes"));
            g_ptr_array_add (bases, g_strdup ("/usr/share/themes"));
            g_ptr_array_add (bases, g_build_filename (g_get_home_dir (), ".themes", NULL));
            any_of = cinnamon_any;
            n_any = 1;
            break;

        default:
            break;
    }

    for (guint i = 0; i < bases->len; i++)
        scan_base (names, seen, g_ptr_array_index (bases, i), any_of, n_any);

    g_ptr_array_sort (names, cmp_names);
    g_ptr_array_add (names, NULL);

    g_hash_table_destroy (seen);
    g_ptr_array_unref (bases);

    return (gchar **) g_ptr_array_free (names, FALSE);
}
