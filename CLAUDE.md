# Encargo de Mitzon · MUTANTE 0.4.0

Objetivo: compilar y entregar el sintetizador y caja de ritmos VST3 nativo arm64 para Mac con Apple Silicon, destinado a Ableton Live 12. No hace falta acceso a la Mac personal.

1. Con autorización del propietario, usa un repositorio privado de GitHub dedicado. Coloca el CONTENIDO de esta carpeta en la raíz, incluyendo .github/workflows/mac.yml y .gitignore. Comprueba con git ls-files que el workflow está registrado. No subas el ZIP en lugar de las fuentes. No publiques releases ni solicites contraseñas. Si no tienes acceso de escritura a workflows o Actions, indica el permiso concreto que falta.
2. Al subir a main se ejecuta “MUTANTE Apple Silicon”. Si hace falta, usa workflow_dispatch desde la rama predeterminada. No dupliques corridas. Confirma que el SHA de la ejecución coincide con el commit. Revisa el uso de minutos de macOS autorizado en la cuenta.
3. Espera la conclusión. Con GitHub CLI puedes usar gh run list --workflow mac.yml, gh run watch ID --exit-status y gh run view ID --log-failed. En caso de error corrige la causa, conserva los identificadores MtzN y MutA y vuelve a probar. No omitas verificaciones para conseguir un resultado verde. Si cambia el hash de JUCE verifica la fuente antes de cambiarlo.
4. Descarga el artefacto con gh run download ID -n MUTANTE-0.4.0-macOS-arm64 -D entrega. Ejecuta dentro de entrega shasum -a 256 -c SHA256SUMS.txt. Devuelve al usuario el .pkg, el ZIP que contiene el .vst3, las instrucciones, resultados y enlace a la ejecución. Si modificaste código devuelve también las fuentes actualizadas.
5. La firma ad hoc del plugin solo sirve para pruebas. El .pkg no lleva firma Developer ID Installer. Ninguno está notarizado. No cambies ajustes de seguridad. No asegures compatibilidad en Live hasta probar dentro de Live. No uses certificados ni publiques nada sin autorización.

Diagnóstico de Host.cpp por código de salida: 1 argumentos, 2 escaneo, 3 creación de instancia, 4 canales, 5 estado vacío, 6 editor, 7 muestra inválida, 8 silencio. El host usa transporte simulado de 120 BPM, 48 kHz y 128 muestras. La prueba de estado solo comprueba que hay datos y se pueden reenviar a la instancia.
