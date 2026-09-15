#ifndef GUI_H
#define GUI_H

/* dependencias (GTK 4) */
#include <gtk/gtk.h>

/*
 * GUI: interfaz GTK 4 de Ana-Trans.
 *
 * Construye la ventana (pestañas Transcripción y Preferencias), reúne la
 * configuración del usuario y entrega el trabajo al motor asíncrono
 * (controller.c) para procesarlo en segundo plano. Esta capa solo pinta
 * widgets y muestra los eventos del motor: no ejecuta ffmpeg ni whisper.
 *
 * [PROYECTO]    lógica de la ventana y de las preferencias.
 * [DEPENDENCIA] GTK 4 (widgets, diálogos), GLib.
 */

void gui_activate (GtkApplication *app);

/*
 * [PROYECTO] Señal "open" de la GApplication (e02): recibe las rutas que un
 * segundo proceso entregó vía GLib/DBus (menú contextual "Transcribir
 * automáticamente") y las encola con el preset predeterminado. Solo toca
 * widgets: llega al hilo principal. Sin ventana activa, no hace nada.
 */
void gui_handle_open (GApplication *app, GFile **files, gint n_files,
                      const gchar *hint, gpointer user_data);

/*
 * [PROYECTO] Presenta la ventana existente (tray, señal open, etc.); si no
 * hay ventana activa, arranca la GUI normal.
 */
void gui_present (GApplication *app);

#endif /* GUI_H */
