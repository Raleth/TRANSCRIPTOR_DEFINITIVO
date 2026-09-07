# Investigación: ejecutable standalone de yt-dlp

## Clasificación de dependencia

**yt-dlp `[OK]`**: proyecto activo, ampliamente utilizado, con releases oficiales,
checksums publicados y soporte explícito para ejecutables standalone de Linux.
No se incorpora como biblioteca enlazada: Ana-Trans ejecutará el binario como un
proceso hijo mediante un vector de argumentos.

## Detalles técnicos verificados

Consulta realizada contra la documentación y la API oficial de GitHub del
repositorio `yt-dlp/yt-dlp`.

- `yt-dlp_linux`: ejecutable standalone Linux x86_64 para **glibc 2.17+**.
- URL estable del asset:
  `https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp_linux`.
- Checksums oficiales:
  `https://github.com/yt-dlp/yt-dlp/releases/latest/download/SHA2-256SUMS`.
- La sintaxis oficial de ejecución es `yt-dlp [OPTIONS] [--] URL [URL...]`.
- Los binarios publicados admiten `yt-dlp -U`, pero la actualización automática
  queda fuera de esta primera entrega.
- Los ejecutables empaquetados con PyInstaller incluyen componentes GPLv3+; la
  distribución debe conservar el aviso de terceros correspondiente.

En la consulta del 6 de septiembre de 2026, la API devolvió el release estable
`2026.08.19`; el checksum publicado para `yt-dlp_linux` fue:

```text
58162f9bfdc27458ea47bfcb311cf47028f17d8154a8bf7d689861d46399230a  yt-dlp_linux
```

El plan no fija ese número: siempre descargará binario y manifiesto del mismo
release estable y validará que la entrada `yt-dlp_linux` coincida.

## Contrato de invocación propuesto

Perfil inicial:

```text
yt-dlp
  --no-playlist
  --no-overwrites
  --newline
  --print after_move:filepath
  -f bestvideo[ext=mp4]+bestaudio[ext=m4a]/best[ext=mp4]/best
  --merge-output-format mp4
  -o <directorio>/%(title).180B [%(id)s].%(ext)s
  --
  <URL>
```

La URL se entrega como un elemento de `argv`, nunca mediante `sh -c`. El path
impreso por `after_move:filepath` será la ruta canónica que se añade al lote de
transcripción.

## Decisiones y límites

- Primera entrega: Linux x86_64 únicamente, coherente con `x64-linux`.
- Solo URLs `http` y `https` públicas.
- Sin cookies, credenciales ni lectura del navegador.
- Sin playlists.
- Sin descarga durante configuración de CMake: la instalación ocurre en runtime
  y solo por solicitud del usuario.
- Los tests usarán servidores/ejecutables falsos locales; no dependerán de
  YouTube ni de GitHub.
