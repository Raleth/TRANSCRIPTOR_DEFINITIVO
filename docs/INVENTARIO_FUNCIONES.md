# Inventario de funciones de Ana-Trans

Actualizado con el inicio automático por carpeta tras la migración del 31 de diciembre de 2026. La unidad de recuento es la definición C, incluidas las funciones privadas, los puntos de entrada y los callbacks. Cada variante nativa cuenta por separado en el árbol. El ejecutable de cada sistema incorpora solo la variante seleccionada por CMake.

- [Inventario original de 277 definiciones](INVENTARIO_ORIGINAL.csv) con archivo, línea, clase, dependencias, destino, acción y la evidencia histórica de la revisión anterior.
- [Inventario actual de 326 definiciones](INVENTARIO_ACTUAL.csv) con procedencia, ámbito, firma, dependencias y estado compartido.
- [Informe técnico, criterios y pruebas](MIGRACION_MULTIPLATAFORMA.md).

| Conjunto | Universales | Linux | Windows | Mixtas | Total |
|---|---:|---:|---:|---:|---:|
| Producto inicial | 219 | 2 | 3 | 15 | 239 |
| QA inicial | 34 | 0 | 0 | 4 | 38 |
| Producto actual | 233 | 14 | 16 | 0 | 263 |
| QA actual | 57 | 4 | 2 | 0 | 63 |

Las líneas originales corresponden a la copia local anterior a esta migración, que ya contenía cambios sin confirmar. Las líneas actuales enlazan a la revisión auditada. Los vínculos de la revisión previa se sustituyeron por referencias al código vigente.

## Lectura del grafo de dependencias

Se analizaron las unidades de compilación de los presets con Clang y la base de órdenes de Ninja. Se completaron las ramas exclusivas de Windows desde sus fuentes y se comprobaron en MSVC. Se identificaron los callbacks de GTK, GLib, Whisper y los escritores registrados. Se cotejaron además los nombres y las líneas de todas las definiciones en ambos árboles.

- **Referencias propias** recoge llamadas directas y direcciones de funciones entregadas a otra API. **Llamadas indirectas** nombra los campos de función. Los destinos posibles recogen los callbacks del producto y las implementaciones registradas de escritura.
- **Dependencias transitivas** agrupa nombres alcanzables a partir del segundo salto, sin repetir el origen ni sus referencias inmediatas. Se reúnen los recorridos posibles por sistema. Las conexiones se interpretan conservadoramente. Un evento puede activar un callback más tarde y un formato concreto solo usa su escritor.
- Los callbacks instalados por pruebas aparecen en el código que los registra. Los nombres que se repiten se distinguen por archivo, plataforma y ejecutable. Las referencias externas incluyen llamadas y expansiones de macros visibles al compilador. Los permisos, los nombres de herramientas y el texto app_auto_help son datos del destino. Las cuatro funciones mixtas de QA incluyen el uso original de 0755 en test_existing_binary_reused_without_download, aunque no tuviera una directiva propia. Las dependencias opcionales de CUDA se anotan por inspección.
- Las variables de archivo y los estáticos locales figuran por función. Las referencias no implican propiedad. La vida útil de los recursos se describe en el informe y los contratos internos.
- La relación es estática y corresponde a esta revisión. Las ejecuciones de QA cubren recorridos funcionales. Un enlace al código no implica cobertura completa de sus ramas.

## Funciones mixtas de la copia inicial

| Original | Función | Destino y decisión |
|---|---|---|
| `qa/tests/fixtures/fake_ytdlp.c:7` | `main` | [`main`](../qa/tests/fixtures/fake_ytdlp.c#L7), [`app_arguments`](../src/app/arguments_linux.c#L4) (Linux), [`app_arguments`](../src/app/arguments_windows.c#L4) (Windows). Usar app_arguments, comprobar y vaciar la salida antes de terminar. |
| `qa/tests/integration/download-install/test.c:24` | `make_fixture` | [`make_fixture`](../qa/tests/integration/download-install/test.c#L19). Compartir datos de la plataforma. |
| `qa/tests/integration/download-install/test.c:107` | `test_install_corrupt_checksum` | [`test_install_corrupt_checksum`](../qa/tests/integration/download-install/test.c#L102). Compartir datos de la plataforma. |
| `qa/tests/integration/download-install/test.c:155` | `test_existing_binary_reused_without_download` | [`test_existing_binary_reused_without_download`](../qa/tests/integration/download-install/test.c#L150). Sustituir el modo 0755 fijo de la prueba por el permiso configurado. |
| `src/cleanup.c:64` | `set_signal_handler` | [`cleanup_watch`](../src/cleanup/cleanup_linux.c#L73) (Linux), [`cleanup_watch`](../src/cleanup/cleanup_windows.c#L82) (Windows), [`cleanup_unwatch`](../src/cleanup/cleanup_linux.c#L116) (Linux), [`cleanup_unwatch`](../src/cleanup/cleanup_windows.c#L126) (Windows). Extraer registro y restauración. |
| `src/cleanup.c:118` | `signal_cleanup_handler` | [`signal_cleanup_handler`](../src/cleanup/cleanup_linux.c#L58) (Linux), [`signal_cleanup_handler`](../src/cleanup/cleanup_windows.c#L63) (Windows). Extraer interrupción y rutas nativas. |
| `src/cleanup.c:143` | `cleanup_begin` | [`cleanup_begin`](../src/cleanup.c#L86), [`cleanup_try_lock`](../src/cleanup/cleanup_linux.c#L22) (Linux), [`cleanup_try_lock`](../src/cleanup/cleanup_windows.c#L24) (Windows), [`cleanup_watch`](../src/cleanup/cleanup_linux.c#L73) (Linux), [`cleanup_watch`](../src/cleanup/cleanup_windows.c#L82) (Windows). Separar registro y propiedad de temporales. |
| `src/cleanup.c:187` | `cleanup_set_current_wav` | [`cleanup_set_current_wav`](../src/cleanup.c#L139), [`cleanup_watch_file`](../src/cleanup/cleanup_linux.c#L108) (Linux), [`cleanup_watch_file`](../src/cleanup/cleanup_windows.c#L115) (Windows). Delegar la copia utilizable ante una señal. |
| `src/cleanup.c:209` | `cleanup_finish` | [`cleanup_finish`](../src/cleanup.c#L156), [`cleanup_unwatch`](../src/cleanup/cleanup_linux.c#L116) (Linux), [`cleanup_unwatch`](../src/cleanup/cleanup_windows.c#L126) (Windows), [`release_dir`](../src/cleanup.c#L46), [`cleanup_unlock`](../src/cleanup/cleanup_linux.c#L43) (Linux), [`cleanup_unlock`](../src/cleanup/cleanup_windows.c#L48) (Windows). Separar restauración y liberación. |
| `src/config.c:154` | `config_get_ffmpeg_bin` | [`config_get_ffmpeg_bin`](../src/config.c#L154). Configurar nombres y ubicación de herramientas. |
| `src/download.c:85` | `download_managed_tool_path` | [`download_managed_tool_path`](../src/download.c#L79). Configurar el nombre de la herramienta. |
| `src/download.c:157` | `download_ensure_ytdlp` | [`download_ensure_ytdlp`](../src/download.c#L151). Configurar recurso y permisos, conservar la verificación. |
| `src/fmt_docx.c:40` | `docx_write` | [`docx_write`](../src/fmt_docx.c#L40). Usar la API UTF-8 de libzip en ambos sistemas. |
| `src/i18n.c:281` | `set_gettext_language` | [`set_gettext_language`](../src/i18n/i18n_linux.c#L5) (Linux), [`set_gettext_language`](../src/i18n/i18n_windows.c#L6) (Windows). Extraer actualización del entorno del catálogo. |
| `src/launch.c:129` | `launch_tool` | [`launch_tool`](../src/launch.c#L6), [`launch_execute`](../src/launch/launch_linux.c#L7) (Linux), [`launch_execute`](../src/launch/launch_windows.c#L39) (Windows). Compartir validación y normalizar el resultado. |
| `src/main.c:52` | `cli_print_help` | [`cli_print_help`](../src/main.c#L55). Usar la descripción de --auto del adaptador. |
| `src/main.c:267` | `run_application` | [`run_application`](../src/main.c#L223), [`desktop_prepare`](../src/app/desktop_linux.c#L4) (Linux), [`desktop_prepare`](../src/app/desktop_windows.c#L6) (Windows), [`auto_transcribe`](../src/app/app_linux.c#L9) (Linux), [`auto_transcribe`](../src/app/app_windows.c#L7) (Windows). Delegar configuración gráfica y ruta de --auto. |
| `src/main.c:424` | `main` | [`main`](../src/main.c#L367), [`app_arguments`](../src/app/arguments_linux.c#L4) (Linux), [`app_arguments`](../src/app/arguments_windows.c#L4) (Windows). Adquirir argumentos con contrato común. |
| `src/resource_path.h:14` | `resource_path` | [`resource_path`](../src/resource_path.c#L6), [`resources_executable_path`](../src/resources/resources_linux.c#L5) (Linux), [`resources_executable_path`](../src/resources/resources_windows.c#L7) (Windows). Extraer la consulta del ejecutable. |

En QA se contaron las decisiones de plataforma tomadas en macros y datos de prueba, incluido el permiso fijo de la herramienta. En el producto se incluyeron la preparación de rutas para señales y el manejo del arranque. La selección de un acelerador es independiente de esta clasificación.

## Aplicación compartida

### [`src/audio.c`](../src/audio.c)

- **Interfaz del módulo** · [`audio_convert_to_wav`](../src/audio.c#L19), [`audio_build_wav_path`](../src/audio.c#L90)
### [`src/backend.c`](../src/backend.c)

- **Interfaz del módulo** · [`backend_init`](../src/backend.c#L80), [`backend_from_string`](../src/backend.c#L159), [`backend_string_is_valid`](../src/backend.c#L178), [`backend_to_string`](../src/backend.c#L193), [`backend_name`](../src/backend.c#L206), [`backend_description`](../src/backend.c#L213), [`backend_list`](../src/backend.c#L220), [`backend_info`](../src/backend.c#L226), [`backend_is_available`](../src/backend.c#L232), [`backend_unavailable_reason`](../src/backend.c#L239), [`backend_resolve`](../src/backend.c#L246), [`backend_shutdown`](../src/backend.c#L265)
- **Privadas** · [`new_info`](../src/backend.c#L35), [`free_info`](../src/backend.c#L47), [`set_status`](../src/backend.c#L57), [`find_info`](../src/backend.c#L67)
### [`src/batch.c`](../src/batch.c)

- **Interfaz del módulo** · [`batch_is_media_path`](../src/batch.c#L23), [`batch_scan_folder`](../src/batch.c#L68), [`batch_filter_file_list`](../src/batch.c#L107), [`batch_free_file_list`](../src/batch.c#L128)
- **Privadas** · [`is_regular_file`](../src/batch.c#L43), [`list_contains`](../src/batch.c#L50), [`compare_paths`](../src/batch.c#L61)
### [`src/cleanup.c`](../src/cleanup.c)

- **Interfaz del módulo** · [`cleanup_begin`](../src/cleanup.c#L86), [`cleanup_get_wav_dir`](../src/cleanup.c#L127), [`cleanup_get_document_path`](../src/cleanup.c#L133), [`cleanup_set_current_wav`](../src/cleanup.c#L139), [`cleanup_clear_current_wav`](../src/cleanup.c#L150), [`cleanup_finish`](../src/cleanup.c#L156)
- **Privadas** · [`remove_batch_files`](../src/cleanup.c#L26), [`release_dir`](../src/cleanup.c#L46), [`sweep_stale_dirs`](../src/cleanup.c#L55)
### [`src/config.c`](../src/config.c)

- **Interfaz del módulo** · [`config_get_data_dir`](../src/config.c#L36), [`config_init`](../src/config.c#L84), [`config_get_config_file`](../src/config.c#L90), [`config_default_output_dir`](../src/config.c#L97), [`config_get_output_dir`](../src/config.c#L103), [`config_get_download_dir`](../src/config.c#L114), [`config_get_whisper_model`](../src/config.c#L133), [`config_get_ffmpeg_bin`](../src/config.c#L154), [`config_get_transcript_lang`](../src/config.c#L189), [`config_get_transcript_format`](../src/config.c#L200), [`config_get_transcription_backend`](../src/config.c#L211), [`config_set_whisper_model`](../src/config.c#L224), [`config_set_output_dir`](../src/config.c#L233), [`config_set_download_dir`](../src/config.c#L242), [`config_set_transcript_lang`](../src/config.c#L251), [`config_set_transcript_format`](../src/config.c#L260), [`config_set_transcription_backend`](../src/config.c#L269), [`config_get_model_mode`](../src/config.c#L280), [`config_set_model_mode`](../src/config.c#L287), [`config_get_easy_model`](../src/config.c#L296), [`config_set_easy_model`](../src/config.c#L304), [`config_get_ui_language`](../src/config.c#L316), [`config_set_ui_language`](../src/config.c#L324), [`config_save`](../src/config.c#L333)
- **Privadas** · [`config_ensure`](../src/config.c#L49)
### [`src/controller.c`](../src/controller.c)

- **Interfaz del módulo** · [`controller_init`](../src/controller.c#L258), [`controller_start`](../src/controller.c#L304), [`controller_start_folder`](../src/controller.c#L346), [`controller_download_model`](../src/controller.c#L382), [`controller_download_missing_models`](../src/controller.c#L402), [`controller_is_running`](../src/controller.c#L421), [`controller_shutdown`](../src/controller.c#L429)
- **Privadas** · [`dispatch_idle`](../src/controller.c#L64), [`dispatch_destroy`](../src/controller.c#L83), [`publish_event`](../src/controller.c#L93), [`on_batch_progress`](../src/controller.c#L123), [`on_batch_report`](../src/controller.c#L131), [`controller_worker`](../src/controller.c#L138), [`controller_download_worker`](../src/controller.c#L187), [`controller_download_missing_worker`](../src/controller.c#L208), [`controller_finish_locked`](../src/controller.c#L265)
### [`src/download.c`](../src/download.c)

- **Interfaz del módulo** · [`download_managed_tool_path`](../src/download.c#L79), [`download_url_is_valid`](../src/download.c#L130), [`download_default_dir`](../src/download.c#L144), [`download_ensure_ytdlp`](../src/download.c#L151), [`download_ensure_vad_model`](../src/download.c#L204), [`download_video`](../src/download.c#L229)
- **Privadas** · [`run_downloader`](../src/download.c#L38), [`env_or`](../src/download.c#L86), [`verify_sha256`](../src/download.c#L93)
### [`src/fmt_docx.c`](../src/fmt_docx.c)

- **Interfaz del módulo** · [`fmt_docx_register`](../src/fmt_docx.c#L129)
- **Privadas** · [`xml_escape`](../src/fmt_docx.c#L23), [`docx_write`](../src/fmt_docx.c#L40)
### [`src/fmt_latex.c`](../src/fmt_latex.c)

- **Interfaz del módulo** · [`fmt_latex_register`](../src/fmt_latex.c#L71)
- **Privadas** · [`latex_escape`](../src/fmt_latex.c#L11), [`tex_write`](../src/fmt_latex.c#L33)
### [`src/fmt_markdown.c`](../src/fmt_markdown.c)

- **Interfaz del módulo** · [`fmt_markdown_register`](../src/fmt_markdown.c#L38)
- **Privadas** · [`md_write`](../src/fmt_markdown.c#L11)
### [`src/fmt_pdf.c`](../src/fmt_pdf.c)

- **Interfaz del módulo** · [`fmt_pdf_register`](../src/fmt_pdf.c#L130)
- **Privadas** · [`render_paragraph`](../src/fmt_pdf.c#L28), [`write_pdf_bytes`](../src/fmt_pdf.c#L58), [`pdf_write`](../src/fmt_pdf.c#L65)
### [`src/fmt_txt.c`](../src/fmt_txt.c)

- **Interfaz del módulo** · [`fmt_txt_register`](../src/fmt_txt.c#L33)
- **Privadas** · [`txt_write`](../src/fmt_txt.c#L11)
### [`src/formats.c`](../src/formats.c)

- **Interfaz del módulo** · [`formats_init`](../src/formats.c#L31), [`formats_register`](../src/formats.c#L48), [`formats_get`](../src/formats.c#L57), [`formats_get_default`](../src/formats.c#L72), [`formats_list`](../src/formats.c#L84), [`formats_from_string`](../src/formats.c#L92), [`formats_write_text_file`](../src/formats.c#L100)
- **Privadas** · [`ensure_writers`](../src/formats.c#L24)
### [`src/gui.c`](../src/gui.c)

- **Interfaz del módulo** · [`gui_handle_open`](../src/gui.c#L2076), [`gui_activate`](../src/gui.c#L2142)
- **Privadas** · [`free_i18n_bind`](../src/gui.c#L138), [`apply_i18n_to_bind`](../src/gui.c#L146), [`i18n_bind`](../src/gui.c#L171), [`phase_label`](../src/gui.c#L183), [`ui_lang_code_index`](../src/gui.c#L198), [`make_ui_lang_dropdown`](../src/gui.c#L213), [`refresh_ui_language_combo`](../src/gui.c#L243), [`refresh_mode_combo`](../src/gui.c#L284), [`apply_translations`](../src/gui.c#L315), [`apply_translations_idle`](../src/gui.c#L360), [`on_i18n_changed`](../src/gui.c#L369), [`log_line`](../src/gui.c#L384), [`update_status`](../src/gui.c#L408), [`update_file_count`](../src/gui.c#L414), [`handle_dialog_error`](../src/gui.c#L424), [`on_remove_row`](../src/gui.c#L445), [`on_add_url`](../src/gui.c#L474), [`make_file_row`](../src/gui.c#L491), [`add_row_for_path`](../src/gui.c#L520), [`on_remove_url_row`](../src/gui.c#L530), [`make_url_row`](../src/gui.c#L541), [`add_row_for_url`](../src/gui.c#L568), [`remove_url_entry`](../src/gui.c#L580), [`clear_rows`](../src/gui.c#L608), [`list_contains_path`](../src/gui.c#L624), [`append_paths_to_queue`](../src/gui.c#L639), [`on_input_folder_finish`](../src/gui.c#L664), [`on_pick_input_folder`](../src/gui.c#L686), [`on_input_files_finish`](../src/gui.c#L702), [`on_pick_input_files`](../src/gui.c#L730), [`on_output_folder_finish`](../src/gui.c#L741), [`on_pick_output_folder`](../src/gui.c#L759), [`on_model_file_finish`](../src/gui.c#L770), [`on_pick_model_file`](../src/gui.c#L788), [`on_controller_event`](../src/gui.c#L803), [`on_close_request`](../src/gui.c#L960), [`on_process`](../src/gui.c#L976), [`start_processing`](../src/gui.c#L984), [`on_clear`](../src/gui.c#L1112), [`combo_string_index`](../src/gui.c#L1130), [`save_config_cb`](../src/gui.c#L1144), [`schedule_config_save`](../src/gui.c#L1153), [`on_pref_model_changed`](../src/gui.c#L1161), [`on_pref_output_changed`](../src/gui.c#L1171), [`on_pref_lang_changed`](../src/gui.c#L1181), [`on_pref_format_changed`](../src/gui.c#L1198), [`on_pref_ui_lang_changed`](../src/gui.c#L1215), [`on_pref_model_finish`](../src/gui.c#L1239), [`on_pick_pref_model`](../src/gui.c#L1255), [`on_pref_download_changed`](../src/gui.c#L1266), [`update_ytdlp_status`](../src/gui.c#L1276), [`on_pref_download_finish`](../src/gui.c#L1302), [`on_pick_pref_download`](../src/gui.c#L1320), [`on_pref_output_finish`](../src/gui.c#L1331), [`on_pick_pref_output`](../src/gui.c#L1347), [`refresh_model_entry`](../src/gui.c#L1358), [`update_easy_model_status`](../src/gui.c#L1365), [`backend_label`](../src/gui.c#L1401), [`set_backend_selection`](../src/gui.c#L1414), [`refresh_one_backend_group`](../src/gui.c#L1423), [`refresh_backend_controls`](../src/gui.c#L1460), [`build_backend_group`](../src/gui.c#L1466), [`on_backend_toggled`](../src/gui.c#L1503), [`mode_index`](../src/gui.c#L1526), [`mode_from_index`](../src/gui.c#L1534), [`apply_model_mode_visibility`](../src/gui.c#L1540), [`on_pref_mode_changed`](../src/gui.c#L1552), [`on_easy_radio_toggled`](../src/gui.c#L1569), [`start_missing_download`](../src/gui.c#L1586), [`on_pref_download_clicked`](../src/gui.c#L1607), [`build_preferences_tab`](../src/gui.c#L1614), [`apply_progress_style`](../src/gui.c#L1817), [`build_ui`](../src/gui.c#L1831), [`on_window_destroy`](../src/gui.c#L2108)
### [`src/i18n.c`](../src/i18n.c)

- **Interfaz del módulo** · [`i18n_init`](../src/i18n.c#L152), [`i18n_t`](../src/i18n.c#L176), [`i18n_has_language`](../src/i18n.c#L182), [`i18n_language_name`](../src/i18n.c#L192), [`i18n_language_is_rtl`](../src/i18n.c#L256), [`i18n_set_language`](../src/i18n.c#L280), [`i18n_get_language`](../src/i18n.c#L336), [`i18n_is_rtl`](../src/i18n.c#L342), [`i18n_languages`](../src/i18n.c#L348), [`i18n_free_languages`](../src/i18n.c#L373), [`i18n_add_changed_cb`](../src/i18n.c#L380), [`i18n_remove_changed_cb`](../src/i18n.c#L396)
- **Contrato interno** · [`i18n_is_c_locale`](../src/i18n.c#L103)
- **Privadas** · [`locale_dir`](../src/i18n.c#L30), [`compare_str`](../src/i18n.c#L57), [`metadata_value`](../src/i18n.c#L63), [`catalog_path`](../src/i18n.c#L85), [`has_catalog`](../src/i18n.c#L92), [`use_non_c_messages_locale`](../src/i18n.c#L115), [`normalize_locale`](../src/i18n.c#L207), [`system_locale_matching_catalog`](../src/i18n.c#L221)
### [`src/launch.c`](../src/launch.c)

- **Interfaz del módulo** · [`launch_tool`](../src/launch.c#L6)
### [`src/main.c`](../src/main.c)

- **Entrada** · [`main`](../src/main.c#L367)
- **Contrato interno** · [`app_process_local`](../src/main.c#L216)
- **Privadas** · [`cli_report`](../src/main.c#L46), [`cli_print_help`](../src/main.c#L55), [`cli_list_backends`](../src/main.c#L69), [`cli_process`](../src/main.c#L85), [`run_application`](../src/main.c#L223)
### [`src/models.c`](../src/models.c)

- **Interfaz del módulo** · [`models_known`](../src/models.c#L33), [`models_find`](../src/models.c#L39), [`models_get_dir`](../src/models.c#L51), [`models_path`](../src/models.c#L61), [`models_is_downloaded`](../src/models.c#L70), [`models_first_missing`](../src/models.c#L84), [`models_download`](../src/models.c#L94)
### [`src/process.c`](../src/process.c)

- **Interfaz del módulo** · [`process_run_batch`](../src/process.c#L79)
- **Privadas** · [`publish_transcript`](../src/process.c#L23), [`on_whisper_progress`](../src/process.c#L70)
### [`src/resource_path.c`](../src/resource_path.c)

- **Interfaz del módulo** · [`resource_path`](../src/resource_path.c#L6)
### [`src/transcribe.c`](../src/transcribe.c)

- **Interfaz del módulo** · [`transcribe_session_open`](../src/transcribe.c#L172), [`transcribe_session_run`](../src/transcribe.c#L208), [`transcribe_session_close`](../src/transcribe.c#L308)
- **Privadas** · [`whisper_progress_forward`](../src/transcribe.c#L33), [`read_le32`](../src/transcribe.c#L50), [`read_le16`](../src/transcribe.c#L57), [`read_wav_mono`](../src/transcribe.c#L68)
### [`src/transfer.c`](../src/transfer.c)

- **Interfaz del módulo** · [`transfer_fetch`](../src/transfer.c#L11), [`transfer_verify`](../src/transfer.c#L33), [`transfer_temporary`](../src/transfer.c#L57), [`transfer_install`](../src/transfer.c#L76)

## Aplicación en Linux

### [`src/app/app_linux.c`](../src/app/app_linux.c)

- **Contrato interno** · [`auto_transcribe`](../src/app/app_linux.c#L9)
### [`src/app/arguments_linux.c`](../src/app/arguments_linux.c)

- **Contrato interno** · [`app_arguments`](../src/app/arguments_linux.c#L4)
### [`src/app/desktop_linux.c`](../src/app/desktop_linux.c)

- **Contrato interno** · [`desktop_prepare`](../src/app/desktop_linux.c#L4)
### [`src/cleanup/cleanup_linux.c`](../src/cleanup/cleanup_linux.c)

- **Contrato interno** · [`cleanup_try_lock`](../src/cleanup/cleanup_linux.c#L22), [`cleanup_unlock`](../src/cleanup/cleanup_linux.c#L43), [`cleanup_watch`](../src/cleanup/cleanup_linux.c#L73), [`cleanup_watch_file`](../src/cleanup/cleanup_linux.c#L108), [`cleanup_unwatch`](../src/cleanup/cleanup_linux.c#L116)
- **Privadas** · [`signal_cleanup_handler`](../src/cleanup/cleanup_linux.c#L58), [`take_watch`](../src/cleanup/cleanup_linux.c#L98)
### [`src/i18n/i18n_linux.c`](../src/i18n/i18n_linux.c)

- **Contrato interno** · [`set_gettext_language`](../src/i18n/i18n_linux.c#L5)
### [`src/launch/launch_linux.c`](../src/launch/launch_linux.c)

- **Contrato interno** · [`launch_execute`](../src/launch/launch_linux.c#L7)
### [`src/resources/resources_linux.c`](../src/resources/resources_linux.c)

- **Contrato interno** · [`resources_executable_path`](../src/resources/resources_linux.c#L5)
### [`src/transfer/transfer_linux.c`](../src/transfer/transfer_linux.c)

- **Contrato interno** · [`transfer_http`](../src/transfer/transfer_linux.c#L6)

## Aplicación en Windows

### [`src/app/app_windows.c`](../src/app/app_windows.c)

- **Contrato interno** · [`auto_transcribe`](../src/app/app_windows.c#L7)
### [`src/app/arguments_windows.c`](../src/app/arguments_windows.c)

- **Contrato interno** · [`app_arguments`](../src/app/arguments_windows.c#L4)
### [`src/app/desktop_windows.c`](../src/app/desktop_windows.c)

- **Contrato interno** · [`desktop_prepare`](../src/app/desktop_windows.c#L6)
### [`src/cleanup/cleanup_windows.c`](../src/cleanup/cleanup_windows.c)

- **Contrato interno** · [`cleanup_try_lock`](../src/cleanup/cleanup_windows.c#L24), [`cleanup_unlock`](../src/cleanup/cleanup_windows.c#L48), [`cleanup_watch`](../src/cleanup/cleanup_windows.c#L82), [`cleanup_watch_file`](../src/cleanup/cleanup_windows.c#L115), [`cleanup_unwatch`](../src/cleanup/cleanup_windows.c#L126)
- **Privadas** · [`wide_path`](../src/cleanup/cleanup_windows.c#L18), [`signal_cleanup_handler`](../src/cleanup/cleanup_windows.c#L63), [`take_watch`](../src/cleanup/cleanup_windows.c#L105)
### [`src/i18n/i18n_windows.c`](../src/i18n/i18n_windows.c)

- **Contrato interno** · [`set_gettext_language`](../src/i18n/i18n_windows.c#L6)
### [`src/launch/launch_windows.c`](../src/launch/launch_windows.c)

- **Contrato interno** · [`launch_execute`](../src/launch/launch_windows.c#L39)
- **Privadas** · [`command_line`](../src/launch/launch_windows.c#L7)
### [`src/resources/resources_windows.c`](../src/resources/resources_windows.c)

- **Contrato interno** · [`resources_executable_path`](../src/resources/resources_windows.c#L7)
### [`src/transfer/transfer_windows.c`](../src/transfer/transfer_windows.c)

- **Contrato interno** · [`transfer_http`](../src/transfer/transfer_windows.c#L14)

## Pruebas y auxiliares

### [`qa/tests/fixtures/fake_ytdlp.c`](../qa/tests/fixtures/fake_ytdlp.c)

- **Universal · Entrada** · [`main`](../qa/tests/fixtures/fake_ytdlp.c#L7)
### [`qa/tests/integration/backend/test.c`](../qa/tests/integration/backend/test.c)

- **Universal · Entrada** · [`main`](../qa/tests/integration/backend/test.c#L158)
- **Universal · Privadas** · [`test_backend_strings`](../qa/tests/integration/backend/test.c#L21), [`test_backend_detection`](../qa/tests/integration/backend/test.c#L43), [`test_openblas_matmul`](../qa/tests/integration/backend/test.c#L78)
### [`qa/tests/integration/cli/test.c`](../qa/tests/integration/cli/test.c)

- **Universal · Entrada** · [`main`](../qa/tests/integration/cli/test.c#L22)
- **Universal · Privadas** · [`expect_output`](../qa/tests/integration/cli/test.c#L9)
### [`qa/tests/integration/controller-download/test.c`](../qa/tests/integration/controller-download/test.c)

- **Universal · Entrada** · [`main`](../qa/tests/integration/controller-download/test.c#L191)
- **Universal · Privadas** · [`on_event`](../qa/tests/integration/controller-download/test.c#L19), [`quit_loop`](../qa/tests/integration/controller-download/test.c#L56), [`count_event`](../qa/tests/integration/controller-download/test.c#L64), [`test_folder_without_media`](../qa/tests/integration/controller-download/test.c#L72), [`test_shutdown_with_pending_events`](../qa/tests/integration/controller-download/test.c#L102), [`test_controller_downloads_before_processing`](../qa/tests/integration/controller-download/test.c#L121)
### [`qa/tests/integration/desktop/test_linux.c`](../qa/tests/integration/desktop/test_linux.c)

- **Linux · Entrada** · [`main`](../qa/tests/integration/desktop/test_linux.c#L54)
- **Linux · Privadas** · [`receive_files`](../qa/tests/integration/desktop/test_linux.c#L16), [`sent`](../qa/tests/integration/desktop/test_linux.c#L29), [`send_files`](../qa/tests/integration/desktop/test_linux.c#L39)
### [`qa/tests/integration/download-install/test.c`](../qa/tests/integration/download-install/test.c)

- **Universal · Entrada** · [`main`](../qa/tests/integration/download-install/test.c#L170)
- **Universal · Privadas** · [`make_fixture`](../qa/tests/integration/download-install/test.c#L19), [`set_urls`](../qa/tests/integration/download-install/test.c#L37), [`reset_tool_dir`](../qa/tests/integration/download-install/test.c#L50), [`assert_no_leftovers`](../qa/tests/integration/download-install/test.c#L61), [`assert_not_installed`](../qa/tests/integration/download-install/test.c#L74), [`test_install_valid_checksum`](../qa/tests/integration/download-install/test.c#L81), [`test_install_corrupt_checksum`](../qa/tests/integration/download-install/test.c#L102), [`test_download_failure_installs_nothing`](../qa/tests/integration/download-install/test.c#L131), [`test_existing_binary_reused_without_download`](../qa/tests/integration/download-install/test.c#L150)
### [`qa/tests/integration/download/test.c`](../qa/tests/integration/download/test.c)

- **Universal · Entrada** · [`main`](../qa/tests/integration/download/test.c#L58)
- **Universal · Privadas** · [`test_url_validation`](../qa/tests/integration/download/test.c#L8), [`test_download_uses_literal_url`](../qa/tests/integration/download/test.c#L18)
### [`qa/tests/integration/gui/test.c`](../qa/tests/integration/gui/test.c)

- **Universal · Entrada** · [`main`](../qa/tests/integration/gui/test.c#L88)
- **Universal · Privadas** · [`count_rows`](../qa/tests/integration/gui/test.c#L23), [`find_url_entry`](../qa/tests/integration/gui/test.c#L34), [`finish`](../qa/tests/integration/gui/test.c#L50), [`check_queue`](../qa/tests/integration/gui/test.c#L63)
### [`qa/tests/integration/http/test.c`](../qa/tests/integration/http/test.c)

- **Universal · Entrada** · [`main`](../qa/tests/integration/http/test.c#L49)
- **Universal · Privadas** · [`serve`](../qa/tests/integration/http/test.c#L15)
### [`qa/tests/integration/i18n-catalogs/test.c`](../qa/tests/integration/i18n-catalogs/test.c)

- **Universal · Entrada** · [`main`](../qa/tests/integration/i18n-catalogs/test.c#L177)
- **Universal · Privadas** · [`on_language_changed`](../qa/tests/integration/i18n-catalogs/test.c#L25), [`array_contains`](../qa/tests/integration/i18n-catalogs/test.c#L33), [`compare_languages`](../qa/tests/integration/i18n-catalogs/test.c#L43), [`po_languages`](../qa/tests/integration/i18n-catalogs/test.c#L49), [`test_catalog_registration_and_switching`](../qa/tests/integration/i18n-catalogs/test.c#L67), [`test_system_direction_not_inverted`](../qa/tests/integration/i18n-catalogs/test.c#L128)
### [`qa/tests/integration/i18n-layout/test.c`](../qa/tests/integration/i18n-layout/test.c)

- **Universal · Entrada** · [`main`](../qa/tests/integration/i18n-layout/test.c#L88)
- **Universal · Privadas** · [`measure_init`](../qa/tests/integration/i18n-layout/test.c#L28), [`text_width_px`](../qa/tests/integration/i18n-layout/test.c#L36), [`read_msgids`](../qa/tests/integration/i18n-layout/test.c#L52), [`list_has`](../qa/tests/integration/i18n-layout/test.c#L78)
### [`qa/tests/integration/platform/pipe_windows.c`](../qa/tests/integration/platform/pipe_windows.c)

- **Windows · Entrada** · [`main`](../qa/tests/integration/platform/pipe_windows.c#L28)
- **Windows · Privadas** · [`write_blocks`](../qa/tests/integration/platform/pipe_windows.c#L12)
### [`qa/tests/integration/platform/test.c`](../qa/tests/integration/platform/test.c)

- **Universal · Entrada** · [`main`](../qa/tests/integration/platform/test.c#L150)
- **Universal · Privadas** · [`child`](../qa/tests/integration/platform/test.c#L19), [`test_launch`](../qa/tests/integration/platform/test.c#L64), [`run_child`](../qa/tests/integration/platform/test.c#L96), [`test_cleanup`](../qa/tests/integration/platform/test.c#L113)
### [`qa/tests/integration/portability/test.c`](../qa/tests/integration/portability/test.c)

- **Universal · Entrada** · [`main`](../qa/tests/integration/portability/test.c#L121)
- **Universal · Privadas** · [`test_preferences`](../qa/tests/integration/portability/test.c#L11), [`test_batch`](../qa/tests/integration/portability/test.c#L63), [`test_formats`](../qa/tests/integration/portability/test.c#L85)
### [`qa/tests/integration/transcription/test.c`](../qa/tests/integration/transcription/test.c)

- **Universal · Entrada** · [`main`](../qa/tests/integration/transcription/test.c#L63)
- **Universal · Privadas** · [`receive`](../qa/tests/integration/transcription/test.c#L23)
