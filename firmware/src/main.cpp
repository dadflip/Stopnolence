#include <Arduino.h>
#include <M5StickCPlus2.h>
#include "ring.hpp"
#include <M5Unified.h>
#include <M5GFX.h>
#include "EEPROM.h"
#include "Preferences.h"
#include "network_espnow.h"
#include "time.h"

/* ======= SCROLL MODULE ======= */
#include "m5unit_scroll.h"
M5UnitScroll scroll;

Preferences preferences;

#define IDLE 0
#define CHANNEL_CHOICE 1
#define SLEEP 2

// ======================= SCREEN MANAGER =======================
class ScreenManager {
public:
    void initScreen() {
        M5.Display.setRotation(0);
        M5.Display.clear(LIGHTGREY);
        M5.Display.setTextColor(BLACK);
        M5.Display.setTextDatum(CC_DATUM);
        M5.Display.setFont(&Orbitron_Light_24);
        M5.Display.setTextSize(1);
    }

    void screenBackground() {
        M5.Display.drawString("Batterie", 135/2, 190);
    }

    void upgradeScreen() {
        M5.Display.fillRect(0,205,135,30,LIGHTGREY);
        M5.Display.drawString(String(StickCP2.Power.getBatteryLevel()), 135/2, 220);
    }

    void upgradeScreenChannel() {
        M5.Display.fillRect(0,35,135,30,YELLOW);
        M5.Display.fillRect(0,205,135,30,YELLOW);
        M5.Display.drawString(String(channel_number),135/2,50);
        M5.Display.drawString(String(StickCP2.Power.getBatteryLevel()),135/2,220);
    }

    void screenBackgroundChannel() {
        M5.Display.drawString("Channel",135/2,20);
        M5.Display.drawString("Batterie",135/2,190);
    }

    /* ===== AFFICHAGE INTENSITÉ ===== */
    void displayIntensity(uint8_t i){
        M5.Display.fillRect(0,80,135,50,BLACK);
        M5.Display.setTextColor(WHITE);
        M5.Display.drawString("INTENSITY", 67, 90);
        M5.Display.drawString(String(i), 67, 110);
        M5.Display.setTextColor(BLACK);
    }
};

// ======================= VIBRATION MANAGER =======================
class VibrationManager {
public:
    bool state_vibration=false;
    const int pin = G26;
    int intensity=255;

    // === Auto stimulation ===
    unsigned long lastScrollTime = 0;
    unsigned long lastAutoStep   = 0;
    uint8_t minAuto      = 30;        // seuil auto-boost
    uint8_t autoStep     = 2;         // montée progressive
    uint32_t autoDelay   = 30000;      // inactivité avant relance
    uint32_t autoSpeed   = 800;       // vitesse montée

    void begin(int pwmIntensity=255){
        intensity=pwmIntensity;
        pinMode(pin,OUTPUT);
        stop();
    }

    void toggle(){
        state_vibration=!state_vibration;
        analogWrite(pin, state_vibration ? intensity : 0);
    }

    void start(int pwmValue=255){
        intensity=constrain(pwmValue,0,255);
        analogWrite(pin,intensity);
        state_vibration=true;
        lastScrollTime=millis();
        Serial.printf("START VIBRATION %d\n",intensity);
    }

    void stop(){
        state_vibration=false;
        analogWrite(pin,0);
    }

    // ==== AUTO-REBOOST PROGRESSIF ====
    void updateAutonomousIncrease() {
        if (!state_vibration) return;

        if (millis() - lastScrollTime > autoDelay && intensity < 200) {
            if (millis() - lastAutoStep > autoSpeed) {
                intensity = constrain(intensity + autoStep, minAuto, 255);
                analogWrite(pin, intensity);
                lastAutoStep = millis();
            }
        }
    }
};

VibrationManager vibrationManager;

// ======================= STATE MANAGER =======================
class StateManager {
public:
    int state=IDLE;
    bool sleep_state=false;
    long timerScreenSleep=0;
    long intervalScreenSleep=10000;
    unsigned long timer_holding=0;
    bool start_holding=false;
    int time_screen=2;

    ScreenManager *screenManager;
    VibrationManager *vibrationManager;

    StateManager(ScreenManager *sm,VibrationManager *vm):screenManager(sm),vibrationManager(vm){}

    void update(){
        M5.update();
        handleDoubleClick();
        switch(state){
            case IDLE: handleIdle(); break;
            case CHANNEL_CHOICE: handleChannelChoice(); break;
            case SLEEP: handleSleep(); break;
        }
        handlePowerHold();
        delay(10);
    }

private:
    unsigned long lastClickTime=0;
    const unsigned long doubleClickDelay=400;

    void handleDoubleClick(){
        if(M5.BtnA.wasClicked()){
            unsigned long now=millis();
            if(now-lastClickTime<doubleClickDelay){
                vibrationManager->toggle();
                lastClickTime=0;
            } else lastClickTime=now;
        }
    }

    void handleIdle(){
        if(M5.BtnPWR.wasClicked()){
            M5.Display.clear(YELLOW);
            screenManager->screenBackgroundChannel();
            screenManager->upgradeScreenChannel();
            state=CHANNEL_CHOICE;
        }
        if(millis()-timerScreenSleep>intervalScreenSleep && !sleep_state)
            state=SLEEP;
    }

    void handleChannelChoice(){
        if(M5.BtnPWR.wasClicked()){
            M5.Display.clear(LIGHTGREY);
            screenManager->screenBackground();
            screenManager->upgradeScreen();
            state=IDLE;
        }
        if(M5.BtnB.wasClicked()){
            timerScreenSleep=millis();
            channel_number++;
            if(channel_number>8) channel_number=1;
            screenManager->upgradeScreenChannel();
        }
        if(M5.BtnA.wasClicked()){
            preferences.putInt("channel",channel_number);
            M5.Display.drawString("Saved",67,100);
            ESP.restart();
        }
        if(millis()-timerScreenSleep>intervalScreenSleep && !sleep_state)
            state=SLEEP;
    }

    void handleSleep(){
        sleep_state=true;
        M5.Display.sleep();
        state=IDLE;
    }

    void handlePowerHold(){
        if(M5.BtnPWR.isHolding()){
            timerScreenSleep=millis();
            if(!start_holding){
                M5.Display.fillRect(0,60,135,60,RED);
                M5.Display.setTextDatum(CC_DATUM);
                M5.Display.setFont(&Orbitron_Light_24);
                M5.Display.drawString("Power Off :",67,70);
                M5.Display.drawString(String(time_screen)+"s",67,90);
                start_holding=true;
                timer_holding=millis();
            }
            if(millis()-timer_holding>1000){
                time_screen--;
                timer_holding=millis();
                M5.Display.fillRect(0,60,135,60,RED);
                M5.Display.drawString("Power Off :",67,70);
                M5.Display.drawString(String(time_screen)+"s",67,90);
            }
        }

        if(M5.BtnPWR.wasReleasedAfterHold()){
            timer_holding=0;
            time_screen=2;
            M5.Display.clear(LIGHTGREY);
            screenManager->screenBackground();
            screenManager->upgradeScreen();
        }
    }
};

ScreenManager screenManager;
StateManager stateManager(&screenManager,&vibrationManager);

// =============================== SETUP ===============================
void setup(){
    M5.begin();
    Serial.begin(115200);

    preferences.begin("my-app",false);
    channel_number = preferences.getInt("channel",6);

    screenManager.initScreen();
    screenManager.screenBackground();
    screenManager.upgradeScreen();
    vibrationManager.begin(255);

    scroll.begin(&Wire,SCROLL_ADDR,32,33,400000);
    scroll.resetEncoder();

    initESPNOW();
}

// =============================== LOOP ===============================
void loop(){
    stateManager.update();

    // ---- SCROLL = CONTRÔLE MANUEL ----
    int16_t inc = scroll.getIncEncoderValue()*10;
    if(inc!=0){
        vibrationManager.intensity = constrain(vibrationManager.intensity + inc, 0, 255);
        vibrationManager.lastScrollTime = millis(); // Reset auto-ramp
        if(vibrationManager.state_vibration) analogWrite(vibrationManager.pin,vibrationManager.intensity);
        screenManager.displayIntensity(vibrationManager.intensity);
    }

    // ---- AUTO INCRÉMENTATION ANTI-SOMMEIL ----
    vibrationManager.updateAutonomousIncrease();

    // ---- BOUTON SCROLL = ON/OFF ----
    if(scroll.getButtonStatus()){
        vibrationManager.toggle();
        delay(200);
    }

    // ---- ESP NOW TRIGGER ----
    if(flag_start){
        vibrationManager.start(intervalVibration);
        flag_start=false;
    }
}

