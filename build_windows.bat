@echo off
REM ============================================================================
REM  PRISM Q - compilar e instalar en Windows 11 (x64)
REM  Requisitos: Visual Studio 2022 (Community sirve) con "Desarrollo para el
REM  escritorio con C++", CMake 3.22+ y Git. Ejecuta este archivo con doble clic
REM  (o como administrador para que copie el plugin automaticamente).
REM ============================================================================
setlocal
cd /d "%~dp0"

where cmake >nul 2>nul
if errorlevel 1 (
  echo [X] No se encontro CMake. Instalalo desde https://cmake.org/download/ ^(marca "Add to PATH"^).
  pause & exit /b 1
)
where git >nul 2>nul
if errorlevel 1 (
  echo [X] No se encontro Git. Instalalo desde https://git-scm.com/download/win
  pause & exit /b 1
)

echo.
echo [1/3] Configurando (la primera vez descarga JUCE, ~5 minutos)...
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DPRISM_BUILD_TESTS=OFF
if errorlevel 1 goto :error

echo.
echo [2/3] Compilando PRISM Q (VST3 y version Standalone)...
cmake --build build --config Release --target PrismQ_VST3 PrismQ_Standalone --parallel
if errorlevel 1 goto :error

echo.
echo [3/3] Instalando el VST3...
set "SRC=build\src\plugin\PrismQ_artefacts\Release\VST3\PRISM Q.vst3"
set "DST=%CommonProgramFiles%\VST3\PRISM Q.vst3"
xcopy /E /I /Y "%SRC%" "%DST%" >nul 2>nul
if errorlevel 1 (
  echo [!] No se pudo copiar automaticamente ^(hace falta ejecutar como administrador^).
  echo     Copia a mano esta carpeta:
  echo       %CD%\%SRC%
  echo     dentro de:
  echo       %CommonProgramFiles%\VST3\
) else (
  echo [OK] Instalado en %DST%
)
echo.
echo Version independiente ^(sin DAW^): build\src\plugin\PrismQ_artefacts\Release\Standalone\PRISM Q.exe
echo Vuelve a escanear los plugins en tu DAW y busca "PRISM Q".
pause
exit /b 0

:error
echo.
echo [X] Fallo la compilacion. Copia el texto de arriba y compartelo para revisarlo.
pause
exit /b 1
