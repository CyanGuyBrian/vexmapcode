#include "vex.h"
#include <stdio.h>
#include <string>
#include <cstring>
#include <vector>
#include <sstream>
#include <cstdlib>  // atof

using namespace vex;

// Global device instances
brain Brain;

// Four motors: left wheel, right wheel, claw, arm
motor leftMotor (PORT1, ratio18_1, false);
motor rightMotor(PORT2, ratio18_1, true);
motor clawMotor (PORT9, ratio18_1, false);
motor armMotor (PORT3, ratio36_1, true);

// For convenient management, put the four motors into an array
motor *motors[4] = { &leftMotor, &rightMotor, &clawMotor, &armMotor };

// Helper function: split a string
std::vector<std::string> split(const std::string &s, char delim) {
  std::vector<std::string> tokens;
  std::stringstream ss(s);
  std::string item;
  while(std::getline(ss, item, delim)) {
    tokens.push_back(item);
  }
  return tokens;
}

// Parse and execute instructions
void handleCommand(const std::string &cmd) {
  if(cmd.empty()) return;
  printf(cmd.c_str());

  // Split by comma
  std::vector<std::string> parts = split(cmd, ',');
  if(parts.size() < 1) return;

  // Instruction type
  std::string command_type = parts[0];
  Brain.Screen.clearLine(1);
  Brain.Screen.print("Recv cmd: %s", cmd.c_str());

  // If it's a "MOTOR_SPEED" instruction
  // It needs 1 + 4 = 5 fields: ["MOTOR_SPEED","0.5","-0.5","0.3","-0.2"]
  if(command_type == "MOTOR_SPEED" && parts.size() >= 5) {
    // Convert parts[1..4] to floating-point numbers respectively
    // The range is [-1.0, 1.0]
    for(int i=0; i<4; i++){
      double value = atof(parts[i+1].c_str());  // Convert string to double
      // If value > 1.0 or < -1.0, it can be clipped
      if(value > 1.0) value = 1.0;
      if(value < -1.0) value = -1.0;

      // motor speed (percentage)
      // value=0.5 => speed=50
      double speedPCT = value * 100.0;

      // Positive/negative check
      if(speedPCT > 0) {
        motors[i]->spin(forward,  speedPCT, velocityUnits::pct);
      } else if(speedPCT < 0) {
        motors[i]->spin(reverse, -speedPCT, velocityUnits::pct);
      } else {
        // if speedPCT = 0, then stop
        motors[i]->stop();
      }
    }
  }

  else if(command_type == "MOTOR_GOTO" && parts.size() >= 4) {
    int mid = atoi(parts[1].c_str());      // motor ID
    double angleDeg = atof(parts[2].c_str());  // target angle (degrees)
    double speedRpm = atof(parts[3].c_str());  // speed (RPM)

    // Map ID=1 => armMotor, ID=2 => clawMotor
    // Note here that motors[0] = leftMotor, ...
    // You could use a 2-element array for arm/claw, or reorder the big array

    if(mid < 1 || mid > 2) {
      Brain.Screen.print("Invalid ClawArm ID: %d", mid);
      return;
    }

    // Assuming mid=1 => armMotor, mid=2 => clawMotor
    // Then:
    motor* thisMotor = (mid == 1) ? &armMotor : &clawMotor;

    // Set to hold to keep it in place
    thisMotor->setStopping(brakeType::hold);

    // spinToPosition( angleDeg, deg, speedRpm, rpm, wait=false )
    thisMotor->spinToPosition(angleDeg, rotationUnits::deg, speedRpm, velocityUnits::rpm, false);
  }

  else if(command_type == "STOP_ALL") {
    // Stop all motors
    for(int i=0; i<4; i++){
      motors[i]->stop();
    }
  }
  else {
    // Other instructions can be handled as desired, or prompt as unknown
    Brain.Screen.clearLine(2);
    Brain.Screen.print("Unknown cmd: %s", cmd.c_str());
  }
}

int main() {
  // Set the brake mode of the motors
  leftMotor.setStopping(brakeType::hold);   // hold: brakes
  rightMotor.setStopping(brakeType::hold);  // coast: glides with inertia
  clawMotor.setStopping(brakeType::hold);
  armMotor.setStopping(brakeType::hold);

  // Reset current motor position (optional)
  // armMotor.resetRotation();

  // Rotate motor to 90 degrees at 50% speed
  // armMotor.spinToPosition(270, rotationUnits::deg, 50, velocityUnits::rpm, false);
  // clawMotor.spinToPosition(-270, rotationUnits::deg, 50, velocityUnits::rpm, false);

  // Open /dev/serial1
  FILE *fp = fopen("/dev/serial1", "r");
  if(!fp) {
    Brain.Screen.print("Failed to open /dev/serial1");
    return 1;
  }
  Brain.Screen.print("Ready to receive commands...");

  while(true) {
    char buffer[128] = {0};
    if(fgets(buffer, sizeof(buffer), fp) != NULL) {
      size_t len = std::strlen(buffer);
      if(len>0 && (buffer[len-1]=='\n'||buffer[len-1]=='\r')) {
        buffer[len-1] = '\0';
      }
      std::string cmd_str(buffer);
      handleCommand(cmd_str);
    }
    vex::this_thread::sleep_for(10);
  }

  fclose(fp);
  return 0;
}
