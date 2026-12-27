# 🤖 Ignacio – Mascota Robótica del Carnaval de Oruro

![Versión](https://img.shields.io/badge/versión-v0.1.0-blue)
![Estado](https://img.shields.io/badge/estado-En%20Desarrollo-orange)
![Plataforma](https://img.shields.io/badge/plataforma-ESP32--C3-red)
![Licencia](https://img.shields.io/badge/licencia-Propietaria%20(All%20Rights%20Reserved)-critical)


**Ignacio** es una mascota robótica interactiva inspirada
en el Carnaval de Oruro (Bolivia), particularmente en
la tradición de la Diablada.

Cuenta con expresiones animadas, estados de ánimo,
interacción mediante pulsador y reproducción de efectos
sonoros y melodías folklóricas.

El proyecto está desarrollado sobre un ESP32-C3 Super
Mini, una pantalla OLED SSD1306 (128x64) y un buzzer
pasivo, utilizando ESP-IDF v6.0 y LVGL para la
interfaz gráfica.

---

## ✨ Características Actuales (v0.1.0)

- **Modo Mascota (Tamagotchi):** Ignacio tiene estados de ánimo (Neutral, Feliz, Enamorado, Triste, Dormido) y reacciona a las caricias (pulsaciones cortas).
- **Interacción por pulsador/touch:**
  - *Pulsación corta:* Acariciar al robot (progresión de felicidad).
  - *Pulsación larga:* Entrar al menú principal.
  - *5 pulsaciones rápidas:* Ordenar dormir (entra en Light Sleep).
- **Bajo Consumo:** Uso de `Light Sleep` del ESP32-C3. La pantalla se apaga y el chip ahorra batería hasta recibir una interrupción del botón.
- **Splash Screen:** Pantalla de bienvenida animada con el nombre del robot y jingle de inicio.
- **Sistema de Menú:** Navegación con un solo botón.
- **Motor de Audio:** Reproducción de efectos de sonido y melodías de Diablada mediante PWM (LEDC) en un buzzer pasivo.
- **Configuraciones (En desarrollo):** Pantalla con checkboxes para activar/desactivar funciones futuras (Modo Banda, Mascota, Pomodoro, Sonido).

---

## 📂 Arquitectura del Proyecto

El código sigue una arquitectura modular basada en componentes de ESP-IDF, buscando el bajo acoplamiento y la responsabilidad única:

```text
Robot_carnaval/
├── components/
│   ├── app_fsm/            # Máquina de estados de navegación (Ojos/Menú/Config)
│   ├── display/            # Capa de abstracción I2C + SSD1306/SH1106 + LVGL
│   ├── eyes_ui/            # Animaciones y estados de los ojos de Ignacio
│   ├── menu_ui/            # Pantalla del menú principal
│   ├── option_3d/          # (Experimental) Animación 3D wireframe
│   ├── option_settings_ui/ # Pantalla de configuración con checkboxes
│   ├── robot_audio/        # Catálogo de efectos de sonido (llanto, risa, etc.)
│   ├── robot_life/         # Lógica de vida (tristeza, caricias, timers)
│   ├── robot_sleep/        # Gestión de Light Sleep y bajo consumo
│   ├── robot_settings/     # Persistencia en NVS (en progreso)
│   ├── robot_network/      # (Futuro) Comunicación ESP-NOW para banda
│   ├── sound_engine/       # Motor de reproducción de tonos (LEDC/PWM)
│   └── splash_ui/          # Pantalla de inicio con logo/nombre
├── main/
│   └── main.c              # Punto de entrada, configuración del botón
└── CMakeLists.txt
```

## 🔌 Conexiones de Hardware

La conexión física por defecto para el prototipo es la siguiente:

| **Componente** | **Pin ESP32-C3** | **Notas** |
| :--- | :--- | :--- |
| **OLED SSD1306/SH1106 SDA** | `GPIO 5` | Bus I2C |
| **OLED SSD1306/SH1106 SCL** | `GPIO 6` | Bus I2C |
| **Pulsador / Touch (OUT)** | `GPIO 10` | Activo a nivel bajo (a GND con pull-up interno) |
| **Buzzer Pasivo (+)** | `GPIO 4` | Salida PWM (LEDC) |

**Nota:** La dirección I2C de la pantalla es `0x3C`.

---

## 🎵 Repertorio Musical

Ignacio incluye melodías adaptadas para buzzer pasivo (monofónico), basadas en el folclore boliviano.

### 1. Jingle de Inicio
- **Jingle de Inicio (Marca):** Melodía original de bienvenida.

### 2. Efectos de Estado

| **Efecto** | **Descripción** |
| :--- | :--- |
| `EFFECT_CLICK` / `EFFECT_OK` | Navegación de menú. |
| `EFFECT_HAPPY_1/2/3` | Progresión de felicidad. |
| `EFFECT_LOVE` | Estado de éxtasis. |
| `EFFECT_CRY` | Lloriqueo (tristeza). |
| `EFFECT_SLEEP` | Ronquido (modo sueño). |
| `EFFECT_NEUTRAL` / `EFFECT_WAKEUP` | Transiciones. |

### 3. Canciones de Diablada

- **Estribillo Clásico:** Adaptación de compases 46-65.
- **Melodía del Diablo.**
- **El Clímax.**

---

## 🚀 Compilación y Uso

### Requisitos

- ESP-IDF v5.x / v6.0 instalado y configurado.
- Python y herramientas de compilación configuradas mediante ESP-IDF.

### Procedimiento de compilación

Abrir una terminal de ESP-IDF y ejecutar los siguientes comandos:

```bash
# 1. Clonar o situarse en el directorio del proyecto
cd Robot_carnaval

# 2. Configurar el target
idf.py set-target esp32c3

# 3. Compilar el proyecto
idf.py build

# 4. Flashear el firmware
idf.py flash

# 5. Abrir el monitor serial
idf.py monitor
```

También es posible ejecutar todas las operaciones en un solo comando:

```bash
idf.py build flash monitor
```

**Nota:** Para utilizar una pantalla SH1106 en lugar de una SSD1306, editar el archivo `components/display/display.c` y cambiar las directivas:

```c
#define USE_SSD1306
// #define USE_SH1106
```

La selección debe ajustarse según el controlador de pantalla utilizado.

---

## 💻 Consola de Desarrollador (`dev_console`)

Ignacio incluye una terminal de comandos inspirada en **Source Engine (Valve)** accesible desde la pestaña **`Consola Dev (~)`** del Portal Web (`http://192.168.4.1` al conectarse a la red `IGNACIO-SETUP`).

### Reglas de Sintaxis
* **Comandos sin argumentos:** se escriben en minúsculas y `snake_case` (ej. `status`).
* **Argumentos numéricos:** separados por un espacio (ej. `band_rssi -57`, `sfx 2`).
* **Argumentos de texto:** separados por un espacio y encerrados entre **comillas dobles** (ej. `eyes "happy"`).

---

### 1. Comandos Básicos (Visibles en `help`)

| Comando | Sintaxis / Ejemplo | Descripción |
| :--- | :--- | :--- |
| **`help`** | `help` | Muestra la lista de comandos básicos disponibles en la terminal. |
| **`status`** | `status` | Muestra la memoria RAM libre y mínima histórica (`bytes`), la hora interna del sistema, el umbral `band_rssi` y el brillo OLED configurado. |
| **`eyes`** | `eyes "happy"`<br>`eyes "party"` | Fuerza al instante una expresión facial en la pantalla OLED. Valores válidos: `"neutral"`, `"happy"`, `"sad"`, `"angry"`, `"love"`, `"dizzy"`, `"sleep"`, `"curious"`, `"radar"`, `"alert"`, `"excited"`, `"party"` (o índices `"0"` a `"11"`). |
| **`portal_ui`** | `portal_ui` | Restaura la pantalla OLED a la interfaz del Portal Web tras probar expresiones con `eyes`. |
| **`clear` / `cls`** | `clear` o `cls` | Limpia el historial visual de la consola en el navegador. |

---

### 2. Comandos Avanzados (Calibración y Diagnóstico)

| Comando | Sintaxis / Ejemplo | Rango / Función |
| :--- | :--- | :--- |
| **`sfx`** | `sfx 2` | Reproduce directamente uno de los efectos sonoros del buzzer (`0` a `9`). |
| **`band_rssi`** | `band_rssi -57` | Calibra y guarda en memoria NVS (`portal_cfg`) el umbral RSSI para entrar en Banda de Carnaval (`-75` a `-40` dBm).<br>• `-50 dBm` ≈ 15 cm<br>• `-57 dBm` ≈ 30 cm *(por defecto)*<br>• `-63 dBm` ≈ 60 cm |
| **`oled_bright`** | `oled_bright 80` | Guarda en NVS el porcentaje de brillo/contraste de la pantalla OLED (`10` a `100`%). |
| **`nvs_dump`** | `nvs_dump` | Imprime todas las variables almacenadas actualmente en `portal_cfg` (`nickname`, `wifi_ssid`, tiempos de enfoque `focus/brk`, aviso `eye20`, y horarios `sleep`/`wake`). |
| **`sys_reboot`** | `sys_reboot` | Reinicia por software el microcontrolador ESP32-C3 de forma limpia. |


## 🗺️ Roadmap (Próximas versiones)

- [ ] **v0.2.0:** Finalizar pantalla de Configuración y persistencia en NVS.
- [ ] **v0.3.0:** Implementar comunicación ESP-NOW (`robot_network`) para detección de proximidad (RSSI) y sincronización de banda musical.
- [ ] **v0.4.0:** Añadir más canciones de Diablada (roles de trompeta, trombón y bajo).
- [ ] **v0.5.0:** Integrar juego interactivo ("El Salto del Diablillo").
- [ ] **v1.0.0:** Estabilización, pruebas en feria y documentación final.

---

## 🎭 Inspiración y Créditos

Este proyecto nace como un homenaje a la riqueza cultural del **Carnaval de Oruro, Bolivia**, declarado Patrimonio Oral e Inmaterial de la Humanidad por la UNESCO.

La estética de Ignacio está inspirada en la indumentaria y las máscaras de la **Diablada**.

### Créditos musicales y partituras

- Las adaptaciones melódicas para buzzer están basadas en partituras de banda de la Diablada de Oruro.
- Agradecimiento especial a **Partituras Folklóricas Trompeta** (Facebook/YouTube/TikTok) por la recopilación *"Selección de Diabladas Carnaval 2022 - Diablada"* (Banda Espectacular Sin Par Bolívar), utilizada como referencia para las transcripciones.
- Inspiración general en las bandas tradicionales de Oruro (Poopó, etc.).

---

## ⚠️ Licencia y Derechos de Autor

**Copyright © 2024 Rodrigo Calle Condori. Todos los derechos reservados.**

Este proyecto es de **carácter propietario**. El código fuente, diseño, partituras adaptadas y documentación son propiedad exclusiva del autor.

**No está permitida** la distribución, copia, modificación, venta o uso comercial de este software o de cualquiera de sus partes sin el consentimiento previo y por escrito del autor.

Este proyecto se encuentra en una etapa temprana de desarrollo (**v0.1.0**) y no está disponible para contribuciones abiertas ni para su redistribución pública.

*Para consultas, contacto o colaboración, dirigirse al autor.*