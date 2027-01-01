---
name: compilar-ana-trans
description: Compila y prueba Ana-Trans (TRANSCRIPTOR_DEFINITIVO) en Linux x64, en el mini PC Windows x64 con MSVC o en ambos en paralelo. Úsala para verificar cambios, investigar fallos de compilación o ejecutar QA y CTest de este proyecto.
---

# Compilar y probar Ana-Trans

Lee [las instrucciones del repositorio](../../../AGENTS.md) y [la guía de compilación](../../../docs/COMPILACION.md). Consulta los dos documentos centrales desde la carpeta superior del proyecto, obtenida con `$(xdg-user-dir DESKTOP)/Proyectos`.

- [README.md de Proyectos](../../../../README.md) explica el entorno. Para Windows, consulta las secciones 4, 5 y 8 y, para la GUI, la 6.
- [AGENTS.md de Proyectos](../../../../AGENTS.md) fija el flujo de trabajo y las reglas de la réplica. Si trabajas desde otra copia, consulta los originales en la raíz XDG y confirma la ubicación antes de compilar en Windows.

Usa la plataforma y el perfil solicitados. Por defecto usa Linux Release. Para ambas plataformas, guarda los cambios en Linux y ejecuta el flujo Linux y la preparación de Windows en paralelo. Mantén los fuentes estables durante la tanda. Espera ambos resultados por separado. Si cambian los fuentes, vuelve a validar las plataformas afectadas.

## Linux

Comprueba la revisión de vcpkg de la guía y la ruta `VCPKG_ROOT` del caché de CMake. Si usas un clon externo, indica su ruta absoluta. Ejecuta `./build.sh linux` o `./build.sh linux --debug`. Para QA completo usa `./test.sh` y comprueba el binario correspondiente con `--list-backends`. Ejecuta los perfiles sucesivamente porque comparten dependencias.

## Windows nativo

1. Comprueba que los fuentes están en `Proyectos/TRANSCRIPTOR_DEFINITIVO`. Para este proyecto, Dalel eligió guardar las compilaciones en la carpeta del proyecto en ambos equipos. Verifica que las reglas de Syncthing de ambos extremos excluyen `build/`, `vcpkg/` y `vcpkg_installed/` de este proyecto y permiten replicar los fuentes.
2. Verifica `minipc-control --version` y ejecuta `minipc-control sincronizar` una vez por tanda. `minipc-control iniciar --solo-ssh` es equivalente. Exige éxito antes de compilar. Si falla, diagnostica la sincronización. El indicador de KDE solo informa del alcance de red.
3. Usa `ssh minipc` con CMD. Inicializa MSVC en la misma sesión que CMake. Comprueba la revisión de `vcpkg` dentro del proyecto. Si falta, prepara ahí un clon de la revisión indicada en la guía a partir de `C:\vcpkg` sin cambiar la instalación compartida.
4. Usa los presets nativos desde la raíz de la réplica. El siguiente ejemplo configura, compila y prueba Release desde Linux.

```bash
ssh minipc 'cd /d "%USERPROFILE%\Desktop\proyectos\TRANSCRIPTOR_DEFINITIVO" && call C:\BuildTools\Common7\Tools\VsDevCmd.bat -arch=x64 -host_arch=x64 && set "VCPKG_ROOT=%USERPROFILE%\Desktop\proyectos\TRANSCRIPTOR_DEFINITIVO\vcpkg" && cmake --preset windows && cmake --build --preset windows && ctest --preset windows && build\windows\transcriptor.exe --list-backends'
```

Para Debug cambia `windows` por `windows-debug` en los tres presets y en la ruta del ejecutable. Para una prueba visual usa `minipc-control pantalla` y la sesión gráfica de Windows. Las pruebas con scripts de shell requieren Linux. Corrige los fuentes solo en Linux. Deja el mini PC encendido al terminar.

## Resultados

Indica por plataforma y perfil la sincronización, configuración, compilación, enlace, pruebas ejecutadas y omitidas, ejecución y limitaciones. Distingue la detección de backends de una transcripción real. Si falla una etapa, identifica el primer error y qué etapas quedaron pendientes.
