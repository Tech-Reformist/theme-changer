#ifndef MYSPIN_APP_H
#define MYSPIN_APP_H

typedef struct _App App;

App *app_new  (void);
void app_run  (App *app);       /* show window + gtk_main() */
void app_free (App *app);

#endif /* MYSPIN_APP_H */
