# Raspberry Pi Pico for Devixar

A [Devixar](https://devixar.com) extension for programming the Raspberry Pi
Pico in C with the official Pico SDK. It works with the Pico, Pico W, Pico 2
and Pico 2 W, and with other RP2040 or RP2350 boards the SDK has a board file
for: set yours on the `set(PICO_BOARD …)` line of the project's
`CMakeLists.txt`.


- **Pico: check this computer** says what's missing (cmake, the Arm
  compiler, the SDK, USB permissions) and the one command that installs it
  on Fedora, Debian/Ubuntu, Arch, openSUSE or macOS.
- **Pico: get the SDK** downloads the Pico SDK to `~/pico/pico-sdk`.
- **Pico: new project** makes a project in `~/pico/NAME` and opens it,
  starting from a template:
  - `blink`: the LED blinks and `printf` reaches the computer;
  - `game`: Star Catcher, a catch-the-stars game, with a small kit for a
    128×64 SSD1306 screen, five buttons and a buzzer, and for the Waveshare
    Environment Sensor HAT on the same I2C pins.
- Each project gets its own tasks in `.devixar/tasks.toml`:
  - **Ctrl+F9** builds;
  - **Shift+F10** builds and puts the program on the Pico. It copies the
    `.uf2` to the Pico's drive, mounting it if the desktop didn't, or waits
    for you to plug the Pico in with BOOTSEL held. A Pico that is running
    a program with USB `printf` is restarted by picotool, without the
    button, when picotool has USB access;
  - **serial** shows what the Pico prints, and reconnects after each flash.
- The status bar shows whether the Pico is plugged in, and whether it's in
  BOOTSEL mode, ready to take a program.
- clangd gets `--query-driver` for the Arm compiler, so the editor knows the
  Pico's headers and target from `build/compile_commands.json`.

The extension is an `extension.toml` and one shell script, `pico`, which
also runs on its own: `pico doctor`, `pico sdk`, `pico new NAME [blink|game]`,
`pico build`, `pico flash`, `pico serial`, `pico tasks`. It works on Linux
and macOS, with the bash that comes with macOS.

## Install

In Devixar: Settings → Extensions → Install, and give it
`https://github.com/valicm/devixar-pico`. Or by hand:

```sh
# Linux
git clone https://github.com/valicm/devixar-pico ~/.config/devixar/extensions/pico
# macOS
git clone https://github.com/valicm/devixar-pico "$HOME/Library/Application Support/devixar/extensions/pico"
```

Then run the task **Pico: check this computer** (Alt+Shift+F10).

The tasks, the extension's own and those in each project's
`.devixar/tasks.toml`, find the `pico` script in either folder, so a project
moved between a Mac and a Linux computer keeps working.

## macOS

On a Mac (Apple Silicon or Intel), **Pico: check this computer** asks for:

```sh
xcode-select --install                     # a C compiler for the SDK's tools, and git
brew install cmake picotool                # after installing Homebrew from https://brew.sh
brew install --cask gcc-arm-embedded       # Arm's compiler, with its C library
brew install llvm                          # clangd, for errors in the editor (optional)
```

Arm's compiler lands in `/Applications/ArmGNUToolchain/VERSION/arm-none-eabi/bin`,
and Homebrew links it into its `bin` folder; `pico` finds it in either place.
Homebrew's `arm-none-eabi-gcc` formula has no C library, so the cask is the
one to use. The Pico's BOOTSEL drive shows up as `/Volumes/RPI-RP2` (Pico,
Pico W) or `/Volumes/RP2350` (Pico 2), its serial port as
`/dev/cu.usbmodem…`, and no USB permissions are needed. With picotool from
Homebrew, a Pico running a program with USB `printf` is flashed without the
BOOTSEL button.

## Settings

Environment variables, all optional:

| Variable | Default | Is |
| --- | --- | --- |
| `PICO_SDK_PATH` | `~/pico/pico-sdk` | Where the SDK is. |
| `PICO_PROJECTS` | `~/pico` | Where new projects go. |
| `PICO_TOOLCHAIN_PATH` | | The Arm toolchain's folder, when `arm-none-eabi-gcc` isn't on `PATH` or in `/Applications/ArmGNUToolchain`. |
| `PICO_DRIVE` | | Where the Pico's BOOTSEL drive is mounted, when it isn't found by itself. |

The board is the `set(PICO_BOARD pico …)` line at the top of a project's
`CMakeLists.txt`: `pico`, `pico_w`, `pico2` or `pico2_w`. Changing it starts
the build over by itself.

## USB permissions on Linux

To read the Pico's output, and for picotool to restart it without the
BOOTSEL button, give the logged-in user access to Raspberry Pi USB devices
once (`pico doctor` prints this when it's needed):

```sh
printf '%s\n' 'SUBSYSTEM=="usb", ATTRS{idVendor}=="2e8a", TAG+="uaccess"' \
              'SUBSYSTEM=="tty", ATTRS{idVendor}=="2e8a", TAG+="uaccess"' \
  | sudo tee /etc/udev/rules.d/70-pico.rules
sudo udevadm control --reload && sudo udevadm trigger
```

## The game template

`templates/game/` has the game, `main.c`, and the kit it uses:

- `kidpico.h`, `kidpico.c`: a 128×64 SSD1306 screen on I2C (SDA GP4, SCL GP5),
  buttons on GP14 to GP18 and a passive buzzer on GP20, with simple commands.
  The wiring is at the top of `kidpico.h`.
- `envhat.h`, `envhat.c`: the five sensors of the Waveshare Environment Sensor
  HAT (temperature, humidity, pressure, light, UV, air quality, tilt), wired
  to the same I2C pins through the HAT's small 4-pin header. The wiring is at
  the top of `envhat.h`.
- `sensirion_gas_index_algorithm.c/.h`: Sensirion's VOC index algorithm,
  BSD-3-Clause; its licence is at the top of both files.

`pico new` puts every `.c` file of the template into `add_executable`.
