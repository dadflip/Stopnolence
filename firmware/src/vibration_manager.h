#ifndef VIBRATION_MANAGER_H
#define VIBRATION_MANAGER_H

#include <Arduino.h>

// ======================= VIBRATION MANAGER =======================
// Handles PWM vibration motor control and optional auto-boost

class VibrationManager {
public:
    uint8_t intensity = 0;       // Current PWM intensity (0-255)
    bool state_vibration = false; // True if vibration is active
    uint8_t pin = G26;            // Default motor pin
    unsigned long lastScrollTime = 0; // Time since last user interaction
    unsigned long lastAutoStep = 0;   // Timer for auto increment
    int minAuto = 30;            // Minimum intensity for auto boost
    int autoStep = 5;            // Increment step for auto boost
    unsigned long autoDelay = 30000;  // Delay before auto boost triggers (ms)
    unsigned long autoSpeed = 1000;   // Time between auto increment steps (ms)

    // ==== PUBLIC METHODS ====
    void begin(int pwmIntensity);
    void toggle();
    void start(int pwmValue);
    void stop();
    void updateAutonomousIncrease(); // Called regularly in loop to auto-increase intensity
};

#endif // VIBRATION_MANAGER_H
