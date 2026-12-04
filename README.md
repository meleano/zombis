# Hordas Zombis

Juego de acción y supervivencia 3D para Android inspirado en *Last Z: Survival Shooter*, *Z Route: Redemption* y *Top War: Battle Game*, **100% libre de micropagos, anuncios o temporizadores artificiales** y diseñado para mover **hordas sin restricciones de enemigos simultáneos**.

## Características principales
- **Motor nativo C++20 + OpenGL ES 3.0 Hardware Instancing:** Simulación orientada a datos (SoA), *Spatial Hash Grid* O(1), animación esquelética en GPU, modelos 3D esculpidos con sistema **Dual-LOD automático** (máximo detalle en primera línea + optimización de lejanía sin recortar jamás el número de enemigos).
- **Audio procedural en tiempo real (AAudio):** Sintetizador polifónico de 32 voces y música dinámica adaptativa según la intensidad de la horda y jefes.
- **Combate híbrido:** Control con una mano, auto-disparo inteligente, cámara 3/4 dinámica con botón a vista táctica alta (`3/4 ↔ TOP`), puertas multiplicadoras disparables, barriles explosivos en cadena, cajas de armas/torretas/escudo, fusión de tropas (`Tropa → Élite → Pesado → Cyber-Mech`), convoy blindado (`Buggy → APC → Tanque Titán`), 4 héroes con *Ultimates* y defensa de barricada con Jefes Colosales.
- **3 Modos:** Campaña (5 rutas/biomas), Horda Infinita y Modo Caos (`×1` a `×25` + botón `+500 HORDA`).
- **Progresión orgánica y 32 logros progresivos (Bronce → Leyenda)** que desbloquean armas, vehículos, héroes y mejoras permanentes. Interfaz en Español / Inglés.

## Compilación
Requiere Android SDK (API 35), Android NDK (`28.2.13676358`), CMake `3.22.1` y JDK 17:

```bash
./gradlew assembleDebug
```
