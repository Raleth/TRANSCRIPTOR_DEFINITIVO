# BUG: abort al arrancar — `g_variant_new` con builder ya terminado (sin `@`)

## Síntoma

Al ejecutar `./transcriptor` en modo GUI con applet de bandeja activo
(Plasma / xfce4-panel), aborta durante el arranque:

```
GLib-CRITICAL: g_variant_builder_end: assertion 'valid_builder' failed
GLib-CRITICAL: g_variant_get_type: assertion 'value != NULL' failed
GLib-ERROR: g_variant_new: expected array GVariantBuilder but the built value has type '(null)'
zsh: abort (core dumped)
```

## Reproduce

1. Escritorio con watcher SNI y `./transcriptor` sin argumentos.
2. El applet llama `GetLayout` al registrar el `StatusNotifierItem`.
3. Abort en `menu_item()` (confirmado con backtrace bajo gdb).

## Causa raíz

`src/tray.c`, `menu_item()`:

```c
g_variant_new ("(ia{sv}v)", id, g_variant_builder_end (&props), ...)
```

El formato `"a{sv}"` sin `@` exige un `GVariantBuilder*`, pero se le pasa
el `GVariant*` que ya devolvió `g_variant_builder_end()`. GLib castea ese
puntero a builder, su `valid_builder` falla, devuelve `NULL` y
`g_variant_new` aborta. Mismo patrón en `GetGroupProperties`
(`"(ua(ia{sv}))"` con resultado ya terminado).

Bug adicional encontrado por inspección (no era el del arranque):
`AboutToShowGroup` terminaba el mismo builder dos veces; ya corregido
con dos builders.

## Fix

- `menu_item`: `"(ia{sv}v)"` → `"(i@a{sv}v)"` (el `@` acepta el
  `GVariant*` ya terminado, igual que `build_layout`).
- `GetGroupProperties`: `"(ua(ia{sv}))"` → `"(u@a(ia{sv}))"`.
- `AboutToShowGroup`: builders `empty` y `empty2` separados.

## Verificación

`gdb -batch -ex run ./build/linux/transcriptor`: sin críticas GLib ni
abort durante 30 s de ejecución (antes abortaba en ~0,1 s).
