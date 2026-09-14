# e02s02 — Registro del menú contextual en Linux (freedesktop)

**Maturity:** 3 — Countable  
**Type:** feat  
**Risk:** P1  
**BCPs:** 5

## 1. Business narrative

El usuario ve "Transcribir automáticamente" en el menú contextual del
explorador de archivos, de forma permanente tras instalar la aplicación, sin
que Ana-Trans implemente su propio explorador.

## 2. Problem statement

No existe ningún `.desktop` ni integración de MIME: el SO no tiene forma de
ofrecer la acción sobre archivos de audio y vídeo.

## 3. Actors

- Explorador de archivos compatible freedesktop (GNOME Files/Nautilus y
  compatibles).
- Especificación Desktop Entry / Desktop Actions.
- Binario instalado de Ana-Trans.

## 4. User value

Clic derecho → "Transcribir automáticamente" disponible siempre, para uno o
múltiples archivos seleccionados.

## 5. Main flow

1. Instalación (perfil de usuario) de un `.desktop` con la acción:
   `[Desktop Action transcribir-auto]` y `Exec=transcriptor --auto %F`.
   `%F` entrega todas las rutas seleccionadas en un solo proceso (una sola
   invocación para 200 archivos), en UTF-8, sin shell.
2. `MimeType=` declara los tipos de audio/vídeo soportados para que la acción
   aparezca sobre ellos; `xdg-mime`/`update-desktop-database` refrescan la
   caché de sesión.
3. La acción ejecuta `--auto` (e02s01): entrega a la instancia primaria o lote
   headless con preset predeterminado.
4. Destino de instalación y desinstalación documentados/ejecutables sin tocar
   nada fuera del perfil del usuario (`~/.local/share/applications`).

## 6. Alternative and failure flows

- Escritorio no freedesktop (KDE/Dolphin lee el mismo estándar; se valida en
  GNOME primero): fuera de esta historia.
- Sin binario instalado en PATH: la entrada falla silenciosa del lado del SO;
  el `.desktop` se genera con la ruta real del binario conocida en instalación.
- Sesión Wayland/X11: irrelevante para Desktop Actions.

## 7. Requirements

### ADDED: Acción de escritorio permanente

Debe existir un `.desktop` con la acción "Transcribir automáticamente"
(`--auto %F`) registrada para los MIME types soportados, instalada y
desinstalable desde el perfil de usuario, persistente entre sesiones.

## 8. Acceptance criteria

- `desktop-file-validate` (si está instalado) no reporta errores.
- La acción aparece en el menú contextual de Nautilus sobre un `.wav`/`.mp4`
  de prueba tras `update-desktop-database`.
- Desinstalación elimina la opción.

## 9. Verification

- `./test.sh --test menu_registration_test`
- `./test.sh --group validation`
