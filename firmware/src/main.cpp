#include <Arduino.h>
#include <M5StickCPlus2.h>
#include "ring.hpp"
#include <M5Unified.h>
#include <M5GFX.h>
#include "EEPROM.h"
#include "Preferences.h"
#include "network_espnow.h" // Custom ESP-NOW communication handler
#include "time.h"

/* ======= SCROLL MODULE (rotary encoder input) ======= */
#include "m5unit_scroll.h"
M5UnitScroll scroll;

// ================== INTERNAL MODULAR MANAGERS ==================
// Headers reference external implementations (defined in .cpp files)
// -> ScreenManager   : all UI drawing logic
// -> VibrationManager: motor control / intensity feedback
#include "vibration_manager.h"
#include "m5screen_manager.h"

// ================= global objects & app variables =================
Preferences preferences; // Non-volatile config storage
uint8_t channel_number;   // ← remplacer int par uint8_t
bool flag_start;         // Triggered from ESP-NOW reception
int intervalVibration;   // Remote vibration duration via ESP-NOW
esp_now_encoder_data_t encoder_msg;   //  <── AJOUT OBLIGATOIRE

// ========= MODES / STATES =========
#define IDLE 0
#define CHANNEL_CHOICE 1
#define SLEEP 2
#define MENU_CONFIG 3

// ===== runtime managers =====
VibrationManager vibrationManager;          // Motor driver
ScreenManager screenManager;                // Display controller
MenuManager menuManager(&vibrationManager); // Interactive menu UI

// ===================================================================
//  STATE MANAGER
//  Handles device interaction flow, UI navigation, sleep and power.
// ===================================================================
class StateManager
{
public:
    int state = IDLE;
    bool sleep_state = false;
    long timerScreenSleep = 0;
    long intervalScreenSleep = 10000; // Auto-sleep timeout (ms)
    unsigned long timer_holding = 0;  // Power hold counter
    bool start_holding = false;
    int time_screen = 2; // Seconds required to power-off

    ScreenManager *screenManager;
    VibrationManager *vibrationManager;
    MenuManager *menuManager;

    StateManager(ScreenManager *sm, VibrationManager *vm, MenuManager *mm)
        : screenManager(sm), vibrationManager(vm), menuManager(mm) {}

    // Main loop-driven event dispatcher
    void update()
    {
        M5.update();         // Must be called every frame
        handleDoubleClick(); // BtnA double click = toggle motor

        if (state != SLEEP) // Power button hold disabled during sleep
            handlePowerHold();

        switch (state)
        { // Minimal state machine
        case IDLE:
            handleIdle();
            break;
        case CHANNEL_CHOICE:
            handleChannelChoice();
            break;
        case SLEEP:
            handleSleep();
            break;
        case MENU_CONFIG:
            handleMenuConfig();
            break;
        }
        delay(10); // UI smoothing + debounce relief
    }

private:
    unsigned long lastClickTime = 0;
    const unsigned long doubleClickDelay = 400; // Window for double tap

    // ================= BUTTON A DOUBLE PRESS =================
    void handleDoubleClick()
    {
        if (M5.BtnA.wasClicked())
        {
            unsigned long now = millis();
            if (now - lastClickTime < doubleClickDelay)
            {
                vibrationManager->toggle(); // Fast ON/OFF control
                screenManager->displayIntensity(vibrationManager->intensity);
                lastClickTime = 0; // Reset recognition cycle
            }
            else
                lastClickTime = now;
        }
    }

    // ======================== IDLE MODE ========================
    // Default home screen + free scroll vibration control
    void handleIdle()
    {

        // Short power press → go to channel setup
        if (M5.BtnPWR.wasClicked())
        {
            M5.Display.clear(YELLOW);
            screenManager->screenBackgroundChannel();
            screenManager->upgradeScreenChannel(channel_number, M5.Power.getBatteryLevel());
            state = CHANNEL_CHOICE;
        }

        // Button B = enter menu configuration
        if (M5.BtnB.wasClicked())
        {
            menuManager->enterMenu();
            state = MENU_CONFIG;
            timerScreenSleep = millis();
        }

        // Automatic screen sleep if no interaction
        if (millis() - timerScreenSleep > intervalScreenSleep && !sleep_state)
        {
            state = SLEEP;
        }
        else
        {
            // Live UI refresh (battery + intensity overlay)
            screenManager->upgradeScreen(M5.Power.getBatteryLevel());
            if (vibrationManager->state_vibration)
                screenManager->displayIntensity(vibrationManager->intensity);
        }

        // If device was already asleep, any button wakes display
        if (sleep_state && (M5.BtnA.wasClicked() || M5.BtnB.wasClicked() || M5.BtnPWR.wasClicked()))
        {
            sleep_state = false;
            M5.Display.wakeup();
            screenManager->clearScreen();
            screenManager->screenBackground();
            screenManager->upgradeScreen(M5.Power.getBatteryLevel());
            timerScreenSleep = millis();
            state = IDLE;
        }
    }

    // ======================== CHANNEL SELECTION UI ========================
    // Allows storage in NVS + reboot after save
    void handleChannelChoice()
    {

        // Exit without saving
        if (M5.BtnPWR.wasClicked())
        {
            M5.Display.clear(LIGHTGREY);
            screenManager->screenBackground();
            screenManager->upgradeScreen(M5.Power.getBatteryLevel());
            state = IDLE;
        }

        // B increments channel (loop 1..8)
        if (M5.BtnB.wasClicked())
        {
            timerScreenSleep = millis();
            channel_number++;
            if (channel_number > 8)
                channel_number = 1;
            screenManager->upgradeScreenChannel(channel_number, M5.Power.getBatteryLevel());
        }

        // A saves to flash then restart -> ensures new wireless config takes effect
        if (M5.BtnA.wasClicked())
        {
            preferences.putInt("channel", channel_number);
            M5.Display.drawString("Saved", 67, 100);
            delay(500);
            ESP.restart(); // Soft reboot reloads radio config
        }

        // Sleep timeout
        if (millis() - timerScreenSleep > intervalScreenSleep && !sleep_state)
            state = SLEEP;
    }

    // ======================== MENU NAVIGATION ========================
    void handleMenuConfig()
    {

        // B = exit menu UI
        if (M5.BtnB.wasClicked())
        {
            menuManager->exitMenu();
            state = IDLE;
            screenManager->clearScreen();
            screenManager->screenBackground();
            screenManager->upgradeScreen(M5.Power.getBatteryLevel());
            timerScreenSleep = millis();
            return;
        }

        // A = confirm/select node inside menu tree
        if (M5.BtnA.wasClicked())
        {
            menuManager->handleButtonA();
            timerScreenSleep = millis();

            // If menu closed internally → return home screen
            if (!menuManager->isInMenu())
            {
                state = IDLE;
                screenManager->clearScreen();
                screenManager->screenBackground();
                screenManager->upgradeScreen(M5.Power.getBatteryLevel());
            }
        }

        // Standard auto-screen-off
        if (millis() - timerScreenSleep > intervalScreenSleep && !sleep_state)
            state = SLEEP;
    }

    // ======================== SCREEN SLEEP / ENERGY SAVE ========================
    void handleSleep()
    {
        sleep_state = true;
        M5.Display.sleep(); // Low-power mode
        state = IDLE;       // Remains IDLE but stays blank until key press
    }

    // ======================== POWER-OFF LONG HOLD ========================
    void handlePowerHold()
    {
        if (M5.BtnPWR.isHolding())
        {
            timerScreenSleep = millis();

            // Draw initial confirmation
            if (!start_holding)
            {
                screenManager->drawPowerOffMessage(time_screen);
                start_holding = true;
                timer_holding = millis();
            }

            // Countdown every second
            if (millis() - timer_holding > 1000)
            {
                time_screen--;
                timer_holding = millis();
                screenManager->drawPowerOffMessage(time_screen);

                // Shutdown when countdown reaches zero
                if (time_screen <= 0)
                {
                    M5.Display.clear(TFT_BLACK);
                    M5.Display.drawString("GOODBYE", 67, 120);
                    delay(1000);
                    M5.Power.deepSleep(); // Full hardware shutdown
                }
            }
        }

        // Cancel hold → reset countdown + redraw home
        if (M5.BtnPWR.wasReleasedAfterHold())
        {
            timer_holding = 0;
            time_screen = 2;
            screenManager->clearScreen();
            screenManager->screenBackground();
            screenManager->upgradeScreen(M5.Power.getBatteryLevel());
            start_holding = false;
        }
    }
};

StateManager stateManager(&screenManager, &vibrationManager, &menuManager);

// =============================== SETUP ===============================
// Init device, load channel config, start scroll unit + ESP-NOW
void setup()
{
    M5.begin();
    Serial.begin(115200);

    preferences.begin("my-app", false);
    channel_number = preferences.getInt("channel", 6); // Default = 6

    screenManager.initScreen(); // Display boot layout
    screenManager.screenBackground();
    screenManager.upgradeScreen(M5.Power.getBatteryLevel());
    vibrationManager.begin(255); // Max motor intensity allowed

    scroll.begin(&Wire, SCROLL_ADDR, G32, G33, 400000); // I2C @ 400kHz
    scroll.resetEncoder();

    initESPNOW(); // Wireless activation
}

// =============================== LOOP ===============================
void loop()
{
    stateManager.update(); // Central logic dispatcher

    int16_t inc = scroll.getIncEncoderValue(); // Rotary delta

    if (stateManager.state == MENU_CONFIG)
    {
        /* Scroll navigates menu item list instead of intensity */
        menuManager.updateMenu(inc);
    }

    else if (stateManager.state == IDLE)
    {
        /* Manual real-time vibration intensity control */
        if (inc != 0)
        {
            int16_t step = inc * 10; // 10x sensitivity = smoother feel
            vibrationManager.intensity = constrain(vibrationManager.intensity + step, 0, 255);
            vibrationManager.lastScrollTime = millis();

            if (vibrationManager.state_vibration)
                analogWrite(vibrationManager.pin, vibrationManager.intensity);

            screenManager.displayIntensity(vibrationManager.intensity);
            stateManager.timerScreenSleep = millis(); // Prevent screen sleep
        }

        // Automatic vibration increase if enabled (anti-sleep mode)
        vibrationManager.updateAutonomousIncrease();
    }

    // ================= CLICK SCROLL BUTTON = TOGGLE MOTOR =================
    static bool lastButtonState = false;
    bool currentButtonState = scroll.getButtonStatus();

    if (currentButtonState && !lastButtonState && stateManager.state != MENU_CONFIG)
    {
        vibrationManager.toggle();
        screenManager.displayIntensity(vibrationManager.intensity);
        stateManager.timerScreenSleep = millis();
    }
    lastButtonState = currentButtonState;

    // =============== REMOTE TRIGGER FROM ESP-NOW ===============
    if (flag_start)
    {
        vibrationManager.start(intervalVibration); // Trigger timed vibration
        screenManager.displayIntensity(vibrationManager.intensity);
        stateManager.timerScreenSleep = millis();
        flag_start = false;
    }
}
