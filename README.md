# JDS KickBass
Sidechain de volumen (VST3) para que el bajo deje sitio al bombo.

## Compilar en GitHub
Sube todo a un repositorio, abre la pestaña **Actions** y descarga el archivo de tu sistema en **Artifacts**.

## Instalar
- Windows: copia la carpeta `JDS KickBass.vst3` en `C:\Program Files\Common Files\VST3`
- macOS: cópiala en `/Library/Audio/Plug-Ins/VST3`. Como no está firmado, si macOS lo bloquea:
  `xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/JDS KickBass.vst3"`

En FL Studio: Options > Manage plugins > Find installed plugins.

## Uso
- **SYNC**: sigue el tempo; ponlo en el canal de mezcla del bajo. 1/4 = un pulso por golpe.
- **AUDIO**: se dispara con el bombo. En el mixer selecciona el canal del bombo, clic derecho en la
  flecha del canal del bajo > *Sidechain to this track*. En el plugin: engranaje > Processing >
  Connections, y asigna esa entrada como auxiliar. Ajusta el **Umbral**.
- **MIDI**: cada nota lo dispara. En el wrapper elige un *MIDI input port* y usa el mismo puerto en
  un canal *MIDI Out* con el patrón del bombo.
- **Desfase** adelanta o atrasa la curva; **Mix** controla la intensidad.

Usa JUCE, que tiene su propia licencia (AGPLv3 o comercial).
