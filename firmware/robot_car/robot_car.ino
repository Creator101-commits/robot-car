// Robot car firmware: Arduino glue only. All decision logic lives in the
// Arduino-free RobotCarCore library (firmware/libraries/RobotCarCore) so the
// same code runs in the host unit tests.

#include <Servo.h>

#include "IRremote.h"
#include "RobotCarCore.h"

using namespace robotcar;

IRremote ir(pins::kIrReceiver);
Servo servo_A2;

BtFrameBuffer bt_rx = {{0}, 0};
char active_mode = '\0';
bool bt_holding = false;
unsigned long bt_hold_start_ms = 0;
unsigned long bt_hold_duration_ms = 0;
IrState ir_state{' ', false};

void Move_Forward(int car_speed) {
  digitalWrite(pins::kMotorDirA1, LOW);
  digitalWrite(pins::kMotorDirA2, HIGH);
  digitalWrite(pins::kMotorDirB1, LOW);
  digitalWrite(pins::kMotorDirB2, HIGH);
  analogWrite(pins::kMotorPwmA, car_speed);
  analogWrite(pins::kMotorPwmB, car_speed);
}

void Move_Backward(int car_speed) {
  digitalWrite(pins::kMotorDirA1, HIGH);
  digitalWrite(pins::kMotorDirA2, LOW);
  digitalWrite(pins::kMotorDirB1, HIGH);
  digitalWrite(pins::kMotorDirB2, LOW);
  analogWrite(pins::kMotorPwmA, car_speed);
  analogWrite(pins::kMotorPwmB, car_speed);
}

void Rotate_Left(int car_speed) {
  digitalWrite(pins::kMotorDirA1, LOW);
  digitalWrite(pins::kMotorDirA2, HIGH);
  digitalWrite(pins::kMotorDirB1, HIGH);
  digitalWrite(pins::kMotorDirB2, LOW);
  analogWrite(pins::kMotorPwmA, car_speed);
  analogWrite(pins::kMotorPwmB, car_speed);
}

void Rotate_Right(int car_speed) {
  digitalWrite(pins::kMotorDirA1, HIGH);
  digitalWrite(pins::kMotorDirA2, LOW);
  digitalWrite(pins::kMotorDirB1, LOW);
  digitalWrite(pins::kMotorDirB2, HIGH);
  analogWrite(pins::kMotorPwmA, car_speed);
  analogWrite(pins::kMotorPwmB, car_speed);
}

void STOP() {
  digitalWrite(pins::kMotorDirA1, HIGH);
  digitalWrite(pins::kMotorDirA2, HIGH);
  digitalWrite(pins::kMotorDirB1, HIGH);
  digitalWrite(pins::kMotorDirB2, HIGH);
  analogWrite(pins::kMotorPwmA, 0);
  analogWrite(pins::kMotorPwmB, 0);
}

void apply_motor(MotorCommand cmd) {
  switch (cmd.action) {
    case MotorAction::kForward:
      Move_Forward(cmd.speed);
      break;
    case MotorAction::kBackward:
      Move_Backward(cmd.speed);
      break;
    case MotorAction::kRotateLeft:
      Rotate_Left(cmd.speed);
      break;
    case MotorAction::kRotateRight:
      Rotate_Right(cmd.speed);
      break;
    case MotorAction::kStop:
      STOP();
      break;
    case MotorAction::kNone:
      break;
  }
}

void Infrared_Tracing() {
  LineReading reading;
  reading.left_black = digitalRead(pins::kLineLeft) == 1;
  reading.center_black = digitalRead(pins::kLineCenter) == 1;
  reading.right_black = digitalRead(pins::kLineRight) == 1;
  apply_motor(line_follow_command(reading));
}

int checkdistance() {
  digitalWrite(pins::kUltrasonicTrig, LOW);
  delayMicroseconds(2);
  digitalWrite(pins::kUltrasonicTrig, HIGH);
  delayMicroseconds(10);
  digitalWrite(pins::kUltrasonicTrig, LOW);
  int distance = distance_cm_from_echo_us(pulseIn(pins::kUltrasonicEcho, HIGH));
  delay(10);
  return distance;
}

void Ultrasonic_Avoidance() {
  int front_distance = checkdistance();
  if (avoidance_triggered(front_distance)) {
    STOP();
    delay(100);
    servo_A2.write(180);
    delay(500);
    int left_distance = checkdistance();
    delay(100);
    servo_A2.write(0);
    delay(500);
    int right_distance = checkdistance();
    delay(100);
    MotorAction turn = avoidance_turn(left_distance, right_distance);
    if (turn == MotorAction::kRotateLeft) {
      Rotate_Left(kAvoidTurnSpeed);
    } else {
      Rotate_Right(kAvoidTurnSpeed);
    }
    servo_A2.write(90);
    delay(300);
  } else {
    Move_Forward(kAvoidCruiseSpeed);
  }
}

void handle_bt_message(BtMessage msg) {
  if (msg.kind == BtFrameKind::kTooLong) {
    active_mode = '\0';
    bt_holding = false;
    STOP();
    return;
  }
  if (msg.kind != BtFrameKind::kCommand) {
    return;
  }
  if (ir_preempt_for_frame(ir_state)) {
    STOP();
  }
  switch (msg.command) {
    case 'F':
    case 'B':
    case 'L':
    case 'R':
      active_mode = '\0';
      apply_motor(bt_one_shot(msg.command));
      bt_holding = true;
      bt_hold_start_ms = millis();
      bt_hold_duration_ms = (msg.command == 'F' || msg.command == 'B')
                                ? kBtDriveHoldMs
                                : kBtRotateHoldMs;
      break;
    case 'T':
    case 'A':
      bt_holding = false;
      active_mode = msg.command;
      break;
    case 'S':
      active_mode = '\0';
      bt_holding = false;
      STOP();
      break;
    default:
      break;
  }
}

void ir_remote_control() {
  MotorCommand pending = ir_execute_pending(ir_state);
  if (pending.action != MotorAction::kNone) {
    active_mode = '\0';
    bt_holding = false;
    if (pending.action == MotorAction::kStop) {
      STOP();
    } else {
      apply_motor(pending);
      delay(kIrPulseMs);
      STOP();
    }
  }
  ir_note_keycode(ir_state, (uint8_t)ir.getCode());
}

void setup() {
  Serial.begin(9600);
  bt_frame_reset(bt_rx);
  active_mode = '\0';
  bt_holding = false;
  ir_state.pending = ' ';
  ir_state.armed = false;
  pinMode(pins::kLineLeft, INPUT);
  pinMode(pins::kLineCenter, INPUT);
  pinMode(pins::kLineRight, INPUT);
  pinMode(pins::kMotorDirA1, OUTPUT);
  pinMode(pins::kMotorDirA2, OUTPUT);
  pinMode(pins::kMotorDirB1, OUTPUT);
  pinMode(pins::kMotorDirB2, OUTPUT);
  pinMode(pins::kUltrasonicTrig, OUTPUT);
  pinMode(pins::kUltrasonicEcho, INPUT);
  STOP();
  // Re-initialize Timer2 after AVR init() finishes so the IR ISR fires.
  pinMode(pins::kIrReceiver, INPUT);
  ir.begin();
  servo_A2.attach(pins::kServo);
  servo_A2.write(90);
}

void loop() {
  while (Serial.available() > 0) {
    BtMessage msg;
    if (bt_feed_byte(bt_rx, (char)Serial.read(), msg)) {
      handle_bt_message(msg);
      break;
    }
  }

  if (active_mode == 'T') {
    Infrared_Tracing();
  } else if (active_mode == 'A') {
    Ultrasonic_Avoidance();
  } else if (bt_holding) {
    if ((unsigned long)(millis() - bt_hold_start_ms) >= bt_hold_duration_ms) {
      bt_holding = false;
      STOP();
    }
  } else {
    STOP();
  }

  ir_remote_control();
}
