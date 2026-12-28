# Robot Car

An Android-controlled 4-wheel Arduino UNO robot car with manual Bluetooth driving, IR remote control, obstacle avoidance, and line following.

![The assembled 4-wheel Arduino robot car](robot-car-demo.jpg)

The car uses an HC-05/HC-06 Bluetooth module, an ultrasonic distance sensor on a servo, and three bottom line sensors. All driving decisions live in a clean C++ library (`firmware/libraries/RobotCarCore/`) so the logic can be tested on a computer before flashing the board.

![Line-following and obstacle-avoidance behavior](decision-logic.png)

## Verified checks

- **Decision-logic tests (`make -C firmware/test`):** **132 checks, 0 failures**.
- **Arduino UNO build:** **9,016 bytes flash** (27% of 32,256), **552 bytes RAM** (26% of 2,048).
- **Android app:** Debug build, **3 JUnit tests**, and lint all pass with **0 errors**.

## Controls and wiring

Bluetooth messages use `%X#` (like `%F#` for forward); invalid messages are ignored and frames longer than 4 bytes stop the car. IR remote buttons (Up `0x46`, Down `0x15`, Left `0x44`, Right `0x43`, OK `0x40`) also work alongside Bluetooth.

| Command | Action |
|---|---|
| `F` / `B` | Drive forward / backward |
| `L` / `R` | Turn left / right |
| `S` | Stop |
| `T` | Line-following mode |
| `A` | Obstacle-avoidance mode |

| Arduino pin | Connected to |
|---|---|
| 2, 4, 5 | Motor A direction (IN1, IN2) and speed (PWM) |
| 6, 7, 8 | Motor B speed (PWM) and direction (IN3, IN4) |
| 9, 10, 11 | Left, center, right IR line sensors |
| 12 | IR remote receiver |
| A0, A1, A2 | Ultrasonic Echo, Trigger, and pan servo |

## Run it

```sh
# Test decision logic on your computer
make -C firmware/test

# Build and upload Arduino firmware
arduino-cli core install arduino:avr@1.8.8
arduino-cli lib install Servo@1.1.3
arduino-cli compile --fqbn arduino:avr:uno --libraries firmware/libraries firmware/robot_car
arduino-cli upload  --fqbn arduino:avr:uno --libraries firmware/libraries firmware/robot_car

# Build Android controller app (pair Bluetooth PIN 1234 or 0000 first)
cd android-app && ./gradlew assembleDebug && ./gradlew installDebug
```

**Note:** `firmware/libraries/IRremote/` is vendored with unknown original license headers. Regenerate the decision chart with `uv run --with matplotlib python tools/render_figure.py`.
