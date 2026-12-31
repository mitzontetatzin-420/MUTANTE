# MUTANTE 0.4.0 · beta de código fuente
Instrumento estéreo VST3 para Mac arm64. La compilación en Intel produce un paquete universal con slices x86_64 y arm64; la prueba de ejecución del plugin se realiza en el procesador del runner. Objetivo de uso en Ableton Live 12. Conserva el identificador de la 0.1. Respalda tus proyectos y evita instalar dos versiones al mismo tiempo. El motor cambió y los proyectos previos sonarán distintos.

Para compilar en GitHub Actions, lee CLAUDE.md. El flujo está en .github/workflows/mac.yml. Para instalar el resultado consulta INSTALAR.txt.

## Compilar en Mac
Necesitas Xcode completo configurado, CMake 3.22 o posterior, Git e internet para descargar JUCE 8.0.6. En Terminal escribe `cd ` y arrastra la carpeta MUTANTE descomprimida a la ventana. Pulsa Intro y ejecuta

    bash Compilar.command

El script ejecuta las pruebas del motor, construye el VST3 y un anfitrión de prueba, verifica arm64, firma localmente y prueba la carga, apertura del editor, serialización y salida estéreo. Al terminar abre dist con el instalador, el plugin comprimido, las sumas SHA-256 y resultados. No instala ni sustituye archivos. El resultado queda en build/Mutante_artefacts/Release/VST3/MUTANTE.vst3.

Cierra Live. En Finder usa Ir a la carpeta con ~/Library/Audio/Plug-Ins/VST3/ y copia allí el paquete completo. En Live activa las carpetas de sistema VST3 y vuelve a escanear. Si falla la compilación conserva el primer error de Terminal. No desactives la seguridad de macOS. La firma es local y el paquete no está notarizado. Revisa la licencia de JUCE antes de distribuirlo.

## Primer ensayo
1. Baja el volumen de escucha. Arrastra MUTANTE a una pista MIDI vacía y pulsa Play en Live a 124 BPM. RUN enciende el secuenciador. Apagado permite tocar por MIDI sin el patrón.
2. Selecciona Rim y cambia LENGTH a 15. En Dust prueba 7 y CHANCE 0.55. El bombo sigue a negras. Cada casilla equivale a una semicorchea. M silencia, L bloquea la edición de golpes y las mutaciones. Desbloquea Kick si quieres editarlo.
3. EDIT A y EDIT B eligen qué banco dibujar. MORPH determina qué se escucha. A 0 suena A y a 1 suena B. Entre ambos, cada paso elige banco con un umbral fijo. Las cuatro páginas cubren 64 pasos. Los atenuados están fuera de la longitud activa.
4. MUTATE B cambia golpes de B según CHAOS. Si MORPH estaba en cero lo lleva a B. REWIND intercambia B con el estado anterior a la última mutación o copia A > B. Solo hay un nivel y se pierde al recargar. Los candados se respetan. CHAOS a cero impide mutar.
5. DNA > A sobrescribe los pasos desbloqueados de A con la combinación actual. Lleva MORPH a cero para escucharla y luego usa A > B para iniciar otra familia. No captura el resultado aleatorio de CHANCE. FREEZE impide editar y transformar las rejillas desde el instrumento. Los parámetros, el transporte y la automatización externa siguen activos.
6. ROOT transpone Genesis. En cada casilla de Genesis, Shift + clic sube un semitono y Opción + clic baja uno. El intervalo editable va de −12 a +24 semitonos y se comparte entre A y B. FM regula modulación de frecuencia. LFO1 mueve el filtro y LFO2 el índice FM. LINK abre el filtro y atenúa el bajo al golpear el bombo. Genesis a su vez modula Dust. DELAY mezcla ecos de corchea y corchea con puntillo. DRIVE satura la mezcla. SWING retrasa semicorcheas alternas y MICRO añade retrasos pequeños, excepto al bombo.

## MIDI
Notas 24 a 28 en cualquier canal disparan respectivamente Mutate B, Rewind, A > B, Freeze y Run. Son órdenes diferidas al hilo de interfaz, no eventos de precisión de muestra. En el canal 10, o en cualquier canal con ALL PADS, usa 36 Kick, 38 Snare, 42 Closed, 46 Open, 39 Clap, 37 Rim, 45 Tom y 51 Dust. Las demás notas disparan el sinte monofónico de caída automática. Note Off no corta la cola. Para controlar perillas desde Live expón los parámetros con Configure y asigna los controles MIDI.

## Alcance y validación
El patrón se lee al inicio de cada paso con posición PPQ del anfitrión. No hay cambio cuantizado por compás. Los ajustes de sonido se comparten entre A y B. La semilla de futuras mutaciones y el historial son temporales. Guarda el set para conservar los pasos y parámetros. No hay banco externo de presets.

En Linux se compiló Plugin.cpp a objeto con cabeceras JUCE 8.0.6 y se verificó la sintaxis de Host.cpp. Se ejecutó Tests.cpp en modo optimizado y con AddressSanitizer y UndefinedBehaviorSanitizer, sin detección de fugas por restricciones del entorno. Las pruebas cubren señal de cada voz, repetibilidad, silencio con RUN apagado, extremos de Morph, candado, cambios de tempo, salto a PPQ negativo, longitudes dispares y picos en estrés a 44100, 48000 y 96000 Hz. Repetir con

    c++ -std=c++17 -O2 Tests.cpp -o prueba && ./prueba

Pendiente en Mac real: ejecutar el script, probar en un set vacío a 64, 128 y 256 muestras, verificar loops, cambios de tempo, reapertura del set, edición con el transporte activo, mapeo y render offline. Comparar rendimiento con el editor abierto y cerrado. Ensayar antes de usar en escenario. No se midió la CPU en M1 ni se comprobó compatibilidad con versiones concretas de Live.
