#include <gtk/gtk.h>

#include "app.h"

int
main (int argc, char *argv[])
{
    gtk_init (&argc, &argv);

    App *app = app_new ();
    app_run (app);
    app_free (app);
    return 0;
}
