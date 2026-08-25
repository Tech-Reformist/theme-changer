#include <string.h>

#include "packs.h"

#define SYSTEM_PACK_DIR "/usr/share/myspin-themes/packs"

static gchar *
kv_get (GHashTable *kv, const gchar *key)
{
    const gchar *v = g_hash_table_lookup (kv, key);
    return v != NULL ? g_strdup (v) : NULL;
}

/*
 * Parses plain "key = value" lines. Blank lines, lines starting with '#'
 * or ';', and lines without '=' are ignored. Later duplicates win.
 */
static GHashTable *
parse_conf (const gchar *path)
{
    gchar *contents = NULL;
    GHashTable *kv;
    gchar **lines;

    if (!g_file_get_contents (path, &contents, NULL, NULL))
        return NULL;

    kv = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_free);

    lines = g_strsplit (contents, "\n", -1);
    for (gint i = 0; lines[i] != NULL; i++)
    {
        gchar *line = g_strstrip (lines[i]);
        gchar *eq = strchr (line, '=');

        if (line[0] == '\0' || line[0] == '#' || line[0] == ';' || eq == NULL)
            continue;

        *eq = '\0';
        gchar *key = g_strstrip (line);
        gchar *val = g_strstrip (eq + 1);

        if (key[0] != '\0')
            g_hash_table_replace (kv, g_strdup (key), g_strdup (val));
    }

    g_strfreev (lines);
    g_free (contents);
    return kv;
}

/* Accepts an absolute path or a file:// URI; a relative path is resolved
 * against the manifest's own directory. Always returns a file:// URI. */
static gchar *
normalize_wallpaper (const gchar *value, const gchar *conf_path)
{
    gchar *abs, *uri;

    if (value == NULL || value[0] == '\0')
        return NULL;

    if (g_str_has_prefix (value, "file://"))
        return g_strdup (value);

    if (g_path_is_absolute (value))
    {
        abs = g_strdup (value);
    }
    else
    {
        gchar *dir = g_path_get_dirname (conf_path);
        abs = g_build_filename (dir, value, NULL);
        g_free (dir);
    }

    uri = g_filename_to_uri (abs, NULL, NULL);
    if (uri == NULL)
        g_warning ("%s: cannot turn '%s' into a file URI", conf_path, abs);

    g_free (abs);
    return uri;
}

static ThemePack *
load_pack (const gchar *path)
{
    GHashTable *kv = parse_conf (path);
    ThemePack *pack;
    const gchar *wallpaper_raw;

    if (kv == NULL)
    {
        g_warning ("Cannot read pack file: %s", path);
        return NULL;
    }

    pack = g_new0 (ThemePack, 1);
    pack->path           = g_strdup (path);
    pack->name           = kv_get (kv, "name");
    pack->gtk_theme      = kv_get (kv, "gtk-theme");
    pack->icon_theme     = kv_get (kv, "icon-theme");
    pack->cursor_theme   = kv_get (kv, "cursor-theme");
    pack->cinnamon_theme = kv_get (kv, "cinnamon-theme");

    wallpaper_raw = g_hash_table_lookup (kv, "wallpaper");
    pack->wallpaper_uri = wallpaper_raw != NULL ?
                          normalize_wallpaper (wallpaper_raw, path) : NULL;

    if (pack->name == NULL)
    {
        pack->name = g_path_get_basename (path);
        if (g_str_has_suffix (pack->name, ".conf"))
            pack->name[strlen (pack->name) - strlen (".conf")] = '\0';
    }

    g_hash_table_destroy (kv);

    if (pack->gtk_theme == NULL && pack->icon_theme == NULL &&
        pack->cursor_theme == NULL && pack->cinnamon_theme == NULL &&
        pack->wallpaper_uri == NULL)
    {
        g_warning ("Ignoring pack with no recognized keys: %s", path);
        pack_free (pack);
        return NULL;
    }

    return pack;
}

/* Adds dir/*.conf into @by_basename (basename -> full path), so later
 * directories (the per-user one) override earlier (system) entries. */
static void
collect_conf_paths (const gchar *dir, GHashTable *by_basename)
{
    GDir *d = g_dir_open (dir, 0, NULL);
    const gchar *name;

    if (d == NULL)
        return;

    while ((name = g_dir_read_name (d)) != NULL)
    {
        if (!g_str_has_suffix (name, ".conf"))
            continue;

        gchar *path = g_build_filename (dir, name, NULL);
        if (g_file_test (path, G_FILE_TEST_IS_REGULAR))
            g_hash_table_replace (by_basename, g_strdup (name), path); /* steals path */
        else
            g_free (path);
    }

    g_dir_close (d);
}

static gint
cmp_keys (gconstpointer a, gconstpointer b)
{
    return strcmp ((const gchar *) a, (const gchar *) b);
}

GPtrArray *
packs_load_all (void)
{
    GPtrArray *packs = g_ptr_array_new_with_free_func ((GDestroyNotify) pack_free);
    GHashTable *by_basename = g_hash_table_new_full (g_str_hash, g_str_equal,
                                                     g_free, g_free);
    gchar *user_dir = g_build_filename (g_get_user_config_dir (),
                                        "myspin-themes", "packs", NULL);

    collect_conf_paths (SYSTEM_PACK_DIR, by_basename);
    collect_conf_paths (user_dir, by_basename);
    g_free (user_dir);

    GList *keys = g_list_sort (g_hash_table_get_keys (by_basename), cmp_keys);

    for (GList *l = keys; l != NULL; l = l->next)
    {
        ThemePack *pack = load_pack (g_hash_table_lookup (by_basename, l->data));
        if (pack != NULL)
            g_ptr_array_add (packs, pack);
    }

    g_list_free (keys);
    g_hash_table_destroy (by_basename);
    return packs;
}

void
pack_free (ThemePack *pack)
{
    if (pack == NULL)
        return;

    g_free (pack->name);
    g_free (pack->path);
    g_free (pack->gtk_theme);
    g_free (pack->icon_theme);
    g_free (pack->cursor_theme);
    g_free (pack->cinnamon_theme);
    g_free (pack->wallpaper_uri);
    g_free (pack);
}

void
packs_free (GPtrArray *packs)
{
    g_ptr_array_unref (packs);
}

void
theme_look_free (ThemeLook *look)
{
    g_free (look->gtk_theme);
    g_free (look->icon_theme);
    g_free (look->cursor_theme);
    g_free (look->cinnamon_theme);
    g_free (look->wallpaper_uri);
}

static gboolean
matches (const gchar *pack_value, const gchar *current)
{
    if (pack_value == NULL)          /* key absent from manifest -> don't care */
        return TRUE;
    return g_strcmp0 (pack_value, current) == 0;
}

gboolean
pack_matches_look (const ThemePack *pack, const ThemeLook *look)
{
    return matches (pack->gtk_theme,      look->gtk_theme)      &&
           matches (pack->icon_theme,     look->icon_theme)     &&
           matches (pack->cursor_theme,   look->cursor_theme)   &&
           matches (pack->cinnamon_theme, look->cinnamon_theme) &&
           matches (pack->wallpaper_uri,  look->wallpaper_uri);
}
