# Архитектура прошивки

Прошивка Flix это обычный скетч Arduino, реализованный в однопоточном стиле. Код инициализации находится в функции `setup()`, а главный цикл — в функции `loop()`. Скетч состоит из нескольких файлов, каждый из которых отвечает за определенную подсистему.

<img src="img/dataflow.svg" width=600 alt="Firmware dataflow diagram">

Главный цикл `loop()` работает на частоте 1000 Гц. Передача данных между подсистемами происходит через глобальные переменные:

* `t` *(float)* — текущее время шага, *с*.
* `dt` *(float)* — дельта времени между текущим и предыдущим шагами, *с*.
* `gyro` *(Vector)* — данные с гироскопа, *рад/с*.
* `acc` *(Vector)* — данные с акселерометра, *м/с<sup>2</sup>*.
* `rates` *(Vector)* — отфильтрованные угловые скорости, *рад/с*.
* `attitude` *(Quaternion)* — оценка ориентации (положения) дрона.
* `controlRoll`, `controlPitch`, `controlYaw`, `controlThrottle`, `controlMode` *(float)* — команды управления от пилота, в диапазоне [-1, 1].
* `motors` *(float[4])* — выходные сигналы на моторы, в диапазоне [0, 1].

## Исходные файлы

Исходные файлы прошивки находятся в директории `flix`. Основные файлы:

* [`flix.ino`](https://github.com/okalachev/flix/blob/master/flix/flix.ino) — основной файл Arduino-скетча. Определяет некоторые глобальные переменные и главный цикл.
* [`imu.ino`](https://github.com/okalachev/flix/blob/master/flix/imu.ino) — чтение данных с датчика IMU (гироскоп и акселерометр), калибровка IMU.
* [`rc.ino`](https://github.com/okalachev/flix/blob/master/flix/rc.ino) — чтение данных с RC-приемника, калибровка RC.
* [`estimate.ino`](https://github.com/okalachev/flix/blob/master/flix/estimate.ino) — оценка ориентации дрона, комплементарный фильтр.
* [`control.ino`](https://github.com/okalachev/flix/blob/master/flix/control.ino) — подсистема управления, трехмерный двухуровневый каскадный ПИД-регулятор.
* [`motors.ino`](https://github.com/okalachev/flix/blob/master/flix/motors.ino) — выход PWM на моторы.
* [`mavlink.ino`](https://github.com/okalachev/flix/blob/master/flix/mavlink.ino) — взаимодействие с QGroundControl или [pyflix](https://github.com/okalachev/flix/tree/master/tools/pyflix) через протокол MAVLink.

Вспомогательные файлы:

* [`vector.h`](https://github.com/okalachev/flix/blob/master/flix/vector.h), [`quaternion.h`](https://github.com/okalachev/flix/blob/master/flix/quaternion.h) — библиотеки векторов и кватернионов.
* [`pid.h`](https://github.com/okalachev/flix/blob/master/flix/pid.h) — ПИД-регулятор.
* [`filter.h`](https://github.com/okalachev/flix/blob/master/flix/filter.h) — фильтр нижних частот.

### Подсистема управления

Состояние органов управления обрабатывается в функции `interpretControls()` и преобразуется в **команду управления**, которая включает:

* `attitudeTarget` *(Quaternion)* — целевая ориентация дрона.
* `ratesTarget` *(Vector)* — целевые угловые скорости, *рад/с*.
* `ratesExtra` *(Vector)* — дополнительные (feed-forward) угловые скорости, для управления рысканием в режиме STAB, *рад/с*.
* `torqueTarget` *(Vector)* — целевой крутящий момент, диапазон [-1, 1].
* `thrustTarget` *(float)* — целевая общая тяга, диапазон [0, 1].

Команда управления обрабатывается в функциях `controlAttitude()`, `controlRates()`, `controlTorque()`. Если значение одной из переменных установлено в `NAN`, то соответствующая функция пропускается.

<img src="img/control.svg" width=300 alt="Control subsystem diagram">

Состояние *armed* хранится в переменной `armed`, а текущий режим — в переменной `mode`.

### Консоль

Для вывода данных в консоль используется функция `print()`. Эта функция отправляет данные одновременно в Serial и в консоль MAVLink, которая доступна в QGroundControl по Wi-Fi. Функция поддерживает форматирование, аналогично `printf()`:

```cpp
print("Test value: %.2f\n", testValue);
```

Чтобы добавить консольную команду, отредактируйте функцию `doCommand()` в файле `cli.ino`.

> [!IMPORTANT]
> Не используйте задержки в консольных командах, которые исполняются в полете, иначе дрон **упадет**!
>
> Для наземных команд используйте функцию `pause()` вместо `delay()`. Эта функция реализует задержку, сохраняя MAVLink-соединение.

### Подсистема параметров

Подсистема параметров (`parameters.ino`) использует стандартную библиотеку Preferences.h ESP32 для сохранения параметров в постоянной памяти. Каждый параметр — это обычная глобальная переменная, зарегистрированная в массиве `parameters`.

Для добавления нового параметра:

1. Определите глобальную переменную для параметра, поддерживаются два типа: `float` и `int`.
2. Добавьте запись в массив `parameters` с именем параметра, указателем на переменную и опционально функцией обратного вызова, которую нужно вызвать при изменении параметра.
3. Все остальное будет обработано автоматически.

См. примеры добавления новых параметров в коммитах: [c434107](https://github.com/okalachev/flix/commit/c434107), [a687303](https://github.com/okalachev/flix/commit/a687303).

## Добавление подсистемы

Для добавления новой подсистемы:

1. Создайте новый файл `*.ino` для вашей подсистемы.
2. Определите функции setup и loop для подсистемы, например `setupMySubsystem()` и `loopMySubsystem()`.
3. Используйте класс `Rate`, если вам нужно ограничить частоту цикла, например:

    ```cpp
    Rate mySubsystemRate(100); // 100 Hz

    void loopMySubsystem() {
    	if (!mySubsystemRate) return;
    	// Что-то делайте...
    }
    ```

4. Добавьте вызовы setup и loop в функции `setup()` и `loop()` в файле `flix.ino`.

## Сборка прошивки

Прошивку можно скомпилировать с помощью **Arduino IDE** или используя **командную строку**.

В обоих случаях сначала скачайте исходники прошивки с GitHub:

```bash
git clone https://github.com/okalachev/flix.git && cd flix
```

Также можно скачать исходники прошивки в виде [ZIP-архива](https://github.com/okalachev/flix/archive/refs/heads/master.zip).

### Arduino IDE (Windows, Linux, macOS)

<img src="img/arduino-ide.png" width="400" alt="Flix firmware open in Arduino IDE">

1. Установите [Arduino IDE](https://www.arduino.cc/en/software) (рекомендуется версия 2).
2. Установите ESP32 core версии 3.3.10. [Инструкции](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html#installing-using-arduino-ide).
3. Установите требуемые библиотеки через [Library Manager](https://docs.arduino.cc/software/ide-v2/tutorials/ide-v2-installing-a-library):
   * `FlixPeriph` — последняя версия.
   * `MAVLink` — версия 2.0.33.
4. Откройте скетч `flix/flix.ino` в Arduino IDE.
5. Подключите ESP32 к компьютеру, выберите правильный порт и типа платы в Arduino IDE:
   * *WEMOS D1 MINI ESP32* для ESP32 Mini.
   * *ESP32S3 Dev Module* для ESP32-S3 Super Mini и Flix2.
6. В разделе *Tools* установите *Core Debug Level* в значение *Error*. Для плат ESP32-S3/ESP32-C3/Flix2 установите *USB CDC on Boot* в значение *Enabled*.
7. Скомпилируйте прошивку и загрузите её в плату. [Инструкции](https://docs.arduino.cc/software/ide-v2/tutorials/getting-started/ide-v2-uploading-a-sketch).

### Командная строка (Windows, Linux, macOS)

1. Установите Arduino CLI. [Инструкции](https://arduino.github.io/arduino-cli/installation).

2. Перейдите в папку Flix и скомпилируйте прошивку с помощью `make`. Укажите целевую плату в переменной `TARGET`, например:

   ```bash
   make TARGET=esp32
   make TARGET=esp32s3
   make TARGET=flix2
   ```

   Для загрузки прошивки на плату и подключения к консоли выполните:

   ```bash
   make TARGET=esp32 upload monitor
   ```
