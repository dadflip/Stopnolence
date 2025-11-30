#include "vibration_manager.h"

// ======================= VIBRATION MANAGER IMPLEMENTATION =======================

/**
 * Initialize the vibration motor with a given PWM intensity
 * pwmIntensity Initial intensity (0-255)
 */
void VibrationManager::begin(int pwmIntensity)
{
    intensity = pwmIntensity;
    pinMode(pin, OUTPUT); // Configure the motor pin as output
    stop();               // Ensure motor starts in stopped state
}

/**
 * Toggle vibration motor on/off
 * Updates the PWM output and resets the last interaction timer for auto-boost
 */
void VibrationManager::toggle()
{
    state_vibration = !state_vibration;
    analogWrite(pin, state_vibration ? intensity : 0);
    lastScrollTime = millis(); // Reset auto-increase timer
}

/**
 * Start vibration motor with a specific PWM value
 * pwmValue Desired intensity (0-255)
 */
void VibrationManager::start(int pwmValue)
{
    intensity = constrain(pwmValue, 0, 255); // Clamp value within 0-255
    analogWrite(pin, intensity);
    state_vibration = true;
    lastScrollTime = millis(); // Reset auto-increase timer
    Serial.printf("START VIBRATION %d\n", intensity);
}

/**
 * Stop vibration motor immediately
 */
void VibrationManager::stop()
{
    state_vibration = false;
    analogWrite(pin, 0); // Cut power to motor
}

/**
 * Progressive auto-boost of vibration intensity
 * Called regularly in the loop() to increase intensity gradually if idle
 * Uses minAuto, autoStep, autoDelay, and autoSpeed parameters
 */
void VibrationManager::updateAutonomousIncrease()
{
    if (!state_vibration)
        return; // Only increase if motor is running

    // Check if the delay since last user interaction has passed
    if (millis() - lastScrollTime > autoDelay && intensity < 200)
    {
        // Step increase every autoSpeed milliseconds
        if (millis() - lastAutoStep > autoSpeed)
        {
            intensity = constrain(intensity + autoStep, minAuto, 255); // Clamp between minAuto and 255
            analogWrite(pin, intensity);                               // Update PWM output
            lastAutoStep = millis();                                   // Reset step timer
        }
    }
}
