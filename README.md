# 🤖 Ignacio – Mascota Robótica del Carnaval de Oruro

![Versión](https://img.shields.io/badge/versión-Firmware%20en%20desarrollo-orange)
![Estado](https://img.shields.io/badge/estado-Prototipo%20funcional-blue)
![Plataforma](https://img.shields.io/badge/plataforma-ESP32--C3-red)
![Licencia](https://img.shields.io/badge/licencia-Propietaria%20(All%20Rights%20Reserved)-critical)


**Ignacio** es una mascota robótica interactiva inspirada en el Carnaval de Oruro (Bolivia),
especialmente en la tradición de la Diablada. No es solo una pantalla animada: mantiene un
estado persistente de vínculo y hábitos, reacciona a las caricias, duerme según su horario y
energía, ofrece un temporizador de enfoque y puede detectar a otros Ignacio para formar una
banda musical sincronizada.

El firmware está escrito en C para ESP32-C3 con ESP-IDF 6.0, FreeRTOS y LVGL. El prototipo usa
una pantalla OLED 128×64 (controlador SSD1306 o SH1106), un botón/sensor táctil, un buzzer pasivo
y ESP-NOW para encuentros entre robots.

---

## ✨ Qué hace Ignacio

- **Acompaña e interactúa:** muestra ojos animados y estados como neutral, feliz, triste,
  enamorado, curioso, mareado, alerta, emocionado, enojado y dormido. Un toque corto en la
  pantalla principal cuenta como caricia.
- **Desarrolla vínculo:** guarda una puntuación de relación, nivel, racha de días y recuerdos
  agregados de actividad por hora. La relación modifica frases, personalidad y algunas
  respuestas; los datos sobreviven a reinicios.
- **Tiene rutinas diurnas y nocturnas:** durante el día administra energía y ánimo y puede
  expresarse espontáneamente. En su horario nocturno cabecea y protesta si se insiste; después
  pasa a un modo de bajo consumo o a espera de encuentros.
- **Ayuda a enfocarse:** ofrece temporizadores Pomodoro configurables para Estudio o Trabajo,
  con cuenta regresiva, aviso visual opcional cada 20 minutos y alarma al completar el bloque.
- **Se encuentra con otros robots:** intercambia beacons ESP-NOW, estima proximidad a partir
  del RSSI y, al acercarse lo suficiente, puede tocar música sincronizada en grupo.
- **Permite personalización y diagnóstico:** desde un portal web local se pueden ajustar el
  apodo, horario de sueño, enfoque y opciones; la consola integrada ofrece diagnóstico y pruebas.
- **Hace música y sonidos:** usa un buzzer PWM para efectos expresivos, melodías folklóricas y
  partes instrumentales de la banda.

---

## 📂 Arquitectura del Proyecto

El código sigue una arquitectura modular basada en componentes de ESP-IDF, buscando el bajo acoplamiento y la responsabilidad única:

```text
Robot_carnaval/
├── components/
│   ├── app_fsm/             # Máquina de estados y navegación de la aplicación
│   ├── clock_ui/            # Vista temporal del reloj
│   ├── dev_console/         # Comandos de diagnóstico/prueba
│   ├── display/             # OLED, I2C y soporte LVGL
│   ├── eyes_ui/             # Ojos, estados y expresiones
│   ├── menu_ui/             # Menú principal e información
│   ├── option_*_ui/         # Música, ajustes y pantalla del portal
│   ├── robot_ai/            # Vínculo, hábitos, personalidad y frases
│   ├── robot_audio/         # Efectos, voz sintetizada y repertorio musical
│   ├── robot_life/          # Energía, ánimo, caricias, sueño y enfoque
│   ├── robot_network/       # Descubrimiento ESP-NOW y sincronización de banda
│   ├── robot_settings_nvs/  # Opciones persistentes
│   ├── robot_sleep/         # Light Sleep y restauración de periféricos
│   ├── robot_time/          # Reloj y sincronización horaria
│   ├── sound_engine/        # Generación de tonos PWM/LEDC
│   ├── splash_ui/           # Presentación de inicio
│   └── web_portal/          # AP local, portal cautivo y API web
├── main/main.c              # Inicialización del firmware, botón y eventos
└── CMakeLists.txt           # Proyecto ESP-IDF
```

## 🧠 Inteligencia de Ignacio

La “inteligencia” de Ignacio es **local, ligera y basada en reglas y estadísticas**; no usa
un modelo de lenguaje ni necesita conexión a Internet para reaccionar. El componente
`robot_ai` combina el evento actual, la hora, los hábitos acumulados y el nivel de vínculo para
seleccionar estados de ánimo y frases. La lógica de comportamiento está separada de la interfaz
y el sonido, de modo que un evento puede actualizar la memoria y luego reflejarse en los ojos,
el texto y el buzzer.

### Qué aprende y cómo decide

| Señal o memoria | Algoritmo/comportamiento |
| --- | --- |
| Actividad por hora | Acumula actividad en franjas horarias. Al cambiar el día consolida el día anterior con decaimiento del 15% (`85%` retenido) y suma la nueva actividad. |
| Ritmo de caricias | Actualiza una EMA con `EMA nueva = (7 × EMA anterior + muestra) / 8` (muestra `20` para toque suave y `90` para toque rápido). EMA menor que `42` favorece un perfil tierno; EMA igual o mayor que `62` favorece uno juguetón. |
| Vínculo | Las interacciones válidas aumentan el vínculo, con un enfriamiento de 15 segundos entre ganancias para que repetir muy rápido no lo infle. Si el vínculo supera `50`, pierde 3 puntos al consolidar un día; se limita a `1000`. |
| Nivel | Nivel 1: menos de `80`; nivel 2: `80–299`; nivel 3: `300–699`; nivel 4: `700–1000`. El vínculo inicial es `40`. |
| Hitos y racha | Registra días consecutivos con interacción, sesiones de enfoque y sesiones de banda. Al alcanzar `950` marca el hito veterano; una vez ganado, el decaimiento diario conserva un piso de vínculo de `700`. |
| Respuesta contextual | Considera eventos como despertar, dormir, caricia, encuentro, estudio/enfoque y banda; selecciona frases por contexto, reduce repeticiones recientes y usa el nombre del dueño desde el nivel 3 si está configurado. |

La memoria se almacena en NVS en un registro compacto de 48 bytes, validado al compilar. La
versión actual identifica el formato como `IGN2` y reconoce `IGN1` para migración. El componente
guarda periódicamente y fuerza el guardado antes de entrar en reposo. El sonido de voz es una
prosodia sintetizada con tonos, no voz grabada ni texto-a-voz de red.

## ☀️ Modo diurno y 🌙 modo nocturno

El período nocturno se calcula con la hora local y el horario configurable; por defecto va de
las **22:30 a las 07:00** (zona horaria `BOT4`). Si el reloj todavía no está ajustado, las
decisiones que dependen de la hora pueden no coincidir con la hora real.

### Durante el día

- Un ciclo de vida se actualiza cada 30 segundos: procesa edad/autoguardado de la IA y, mientras
  Ignacio está activo, metabolismo, ánimo y expresiones autónomas.
- La energía comienza en `85` y pierde `6` puntos por ciclo diurno. Al llegar a `12` o menos,
  Ignacio entra en sueño. Una caricia suave también puede inducir sueño si la energía es `35` o
  menos (probabilidad del 60%).
- El afecto baja 4 puntos por ciclo; la curiosidad varía y participa en la elección de ánimo y
  en los pensamientos espontáneos. Puede emitir frases, silbidos o gorjeos.
- En fechas de Carnaval o San Juan existe una condición especial para expresiones de fiesta.
- Cuatro caricias rápidas dentro de la ventana de detección de 550 ms producen mareo. Las
  caricias normales alimentan los contadores emocionales y de vínculo.

### Durante la noche y al dormir

- Al alcanzar el horario de sueño, primero cabecea: ojos somnolientos durante 4,8 segundos y
  cerrados durante 2 segundos. Durante los primeros 80 segundos puede despertar cansado; si se
  insiste, protesta con ojos de enojo durante 3,5 segundos y vuelve a cabecear.
- Cuando duerme, puede usar **Light Sleep**: apaga la pantalla y detiene la radio Wi-Fi; el
  sensor táctil/botón despierta el microcontrolador. Al despertar restaura pantalla y radio,
  estabiliza el hardware, anima los ojos, reproduce un efecto y dice una frase contextual.
- Si está habilitado el Modo Encuentro, puede usar **Radar Standby** en vez de apagar la radio:
  OLED apagada pero ESP-NOW activo para detectar robots cercanos. Esta opción consume más que
  Light Sleep.
- Antes de entrar en reposo se fuerza el guardado de la memoria. Al despertar, Ignacio recupera
  el ciclo normal según su horario y estado.

## 🎮 Controles y pantallas

La operación principal se realiza con un único botón/sensor táctil:

| Estado | Toque corto | Doble toque | Pulsación larga |
| --- | --- | --- | --- |
| Ojos de Ignacio | Caricia | Muestra el reloj durante 8 segundos si Reloj está activado | Abre el menú |
| Menú | Avanza la selección | — | Abre el elemento seleccionado |
| Música | Cambia entre las dos canciones | — | Vuelve a Ignacio |
| Ajustes | Avanza la selección | — | Activa/desactiva la opción; en “Volver” retorna al menú |
| Portal Web | — | — | Cierra el portal y vuelve al menú |

El menú incluye Ignacio, Música, Portal Web, Configuración e Información. Las opciones de
Configuración son Modo Encuentro, Reloj, Pomodoro, Sonido y Volver. El menú Juegos es una
entrada reservada y todavía no tiene una experiencia de juego implementada.

## 🤝 Encuentros y Modo Banda

Con Modo Encuentro activado, Ignacio usa ESP-NOW en el canal 1 y envía beacons aproximadamente
cada 350 ms. Filtra el RSSI con una EMA y aplica histéresis en los límites para evitar que la
proximidad oscile por pequeñas variaciones de señal. Las fases son SOLO, FAR, MEDIUM, NEAR y
FOUND; sus umbrales de firmware aproximados son `-86`, `-76`, `-66` y `-57 dBm` (con umbrales
distintos de salida). El RSSI solo da una estimación: paredes, orientación, antena e interferencia
pueden cambiar mucho la distancia real.

Se admiten hasta cuatro robots en la banda. El menor identificador activo asume el liderazgo;
cuando al menos dos están en zona FOUND, el líder coordina el inicio de la canción y sus vueltas.
Los participantes reciben roles instrumentales dinámicos. Al alejarse o perderse un compañero,
la banda puede detenerse. La opción de encuentro se activa en Ajustes. Nota de implementación:
los umbrales de proximidad activos están definidos como constantes en `robot_network.c`; el
comando `band_rssi` guarda un valor en NVS, pero aún no reemplaza esos umbrales durante la
operación.

## ⏱️ Enfoque / Pomodoro

La opción Pomodoro habilita sesiones de enfoque desde el comportamiento de Ignacio. En el Portal
Web se configura el perfil **Estudio** o **Trabajo**, duración del bloque (por defecto 25 minutos),
descanso (5 minutos) y un aviso de vista/postura cada 20 minutos. Trabajo permite otro intervalo
(por defecto 50/10). El temporizador cuenta segundos, presenta una cuenta regresiva, emite una
alarma al terminar y registra las sesiones completadas como hitos de IA. La sesión se pausa
durante encuentros y al entrar a otras pantallas.

## 🌐 Portal Web y personalización

Desde la opción Portal Web, Ignacio crea un punto de acceso local abierto con el nombre activo
del robot y un sufijo corto de su dirección MAC (por ejemplo, `Ignacio-A1B2`) y sirve una
interfaz web/cautiva en `http://192.168.4.1`. Conecta un teléfono o computadora a esa red y abre
esa dirección. El portal permite configurar el nombre del dueño, un apodo opcional
para Ignacio, horario de sueño, perfil y duración de enfoque, aviso visual, y credenciales del
router para sincronización horaria. Al guardar también puede ajustar el reloj con la hora del
teléfono. Los valores se guardan en NVS; el reloj restaura la última época guardada y luego
intenta sincronizarse una vez con SNTP a través del Wi-Fi configurado. El AP no está protegido
por contraseña: úsalo solo durante la configuración y detén el portal al terminar.

El portal incorpora **Consola Dev (~)** para consultar estado y probar expresiones/sonidos. La
consola de usuario está disponible desde la interfaz web. Los comandos avanzados pueden
modificar ajustes internos o reiniciar el robot, así que deben usarse con cuidado.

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
| `EFFECT_ANGRY` / `EFFECT_CURIOUS` / `EFFECT_DIZZY` | Protesta, curiosidad y mareo. |
| `EFFECT_WHISTLE` | Silbido espontáneo. |
| `EFFECT_STUDY_ALARM` / `EFFECT_EYE20_CHIME` | Fin del bloque de enfoque y pausa visual. |

### 3. Canciones

En el selector musical hay dos pistas: **Diablada de Oruro** y **Viva San José**. Se reproducen
como melodías monofónicas para buzzer; en Modo Banda los robots coordinan el inicio y asignan
partes instrumentales.

---

## 🚀 Compilación y Uso

### Requisitos

- ESP-IDF v6.0 instalado y configurado (target `esp32c3`).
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

**Nota:** Para utilizar una pantalla SH1106 en lugar de una SSD1306, en `components/display/display.c` comenta `USE_SSD1306` y habilita `USE_SH1106`:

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
| **`ai_stats`** | `ai_stats` | Muestra nivel, vínculo y tiempo despierto acumulado. |

Los comandos `clear` / `cls` limpian el historial visual del navegador; son acciones de la
interfaz web y no comandos del firmware.

---

### 2. Comandos Avanzados (Calibración y Diagnóstico)

| Comando | Sintaxis / Ejemplo | Rango / Función |
| :--- | :--- | :--- |
| **`sfx`** | `sfx 2` | Reproduce un efecto del buzzer (índices `0` a `16`). |
| **`band_rssi`** | `band_rssi -57` | Guarda en NVS un valor RSSI (`-75` a `-40` dBm); por ahora no cambia los umbrales compilados que usa la detección de proximidad. |
| **`oled_bright`** | `oled_bright 80` | Guarda en NVS el porcentaje de brillo/contraste de la pantalla OLED (`10` a `100`%). |
| **`nvs_dump`** | `nvs_dump` | Imprime todas las variables almacenadas actualmente en `portal_cfg` (`nickname`, `wifi_ssid`, tiempos de enfoque `focus/brk`, aviso `eye20`, y horarios `sleep`/`wake`). |
| **`sys_reboot`** | `sys_reboot` | Reinicia por software el microcontrolador ESP32-C3 de forma limpia. |
| **`ai_bond`** | `ai_bond 700` | Fija el vínculo para pruebas (0 a 1000); modifica la memoria persistente de IA. |


## 🧭 Estado y límites conocidos

- El firmware es un prototipo funcional en desarrollo; no se publica aquí una versión semántica
  estable. La disponibilidad de cada función depende también de los periféricos conectados.
- El algoritmo de personalidad es heurístico y acotado: guarda estadísticas y elige entre
  respuestas preparadas; no genera lenguaje libre ni aprende modelos nuevos.
- La distancia ESP-NOW es aproximada y depende del entorno. Aunque existe el comando `band_rssi`,
  el umbral que usa actualmente la lógica de proximidad sigue compilado como constantes.
- La opción Juegos está reservada. La banda requiere al menos dos robots compatibles con el
  mismo canal y firmware/configuración compatibles.
- Light Sleep despierta con el botón; Radar Standby mantiene la radio encendida y por eso no
  ofrece el mismo ahorro energético.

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

Este proyecto es un prototipo funcional en desarrollo y no está disponible para contribuciones
abiertas ni para su redistribución pública.

*Para consultas, contacto o colaboración, dirigirse al autor.*