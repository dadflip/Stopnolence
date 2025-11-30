#include "m5screen_manager.h"
#include <Arduino.h>

// Forward declaration of channel_number (extern in main.cpp)
extern int channel_number;

/* ===============================================================
   Display Rotation Configuration (Design Variable)
   Allows runtime orientation control: 0 / 1 / 2 / 3 = (0°,90°,180°,270°)
   Can later be exposed inside the menu for user adjustment.
================================================================= */
uint8_t screenRotation = 0; // <---- MODIFIABLE ANYWHERE IN APP

// ======================= SCREEN MANAGER IMPLEMENTATION =======================
void ScreenManager::initScreen()
{

    /* Set orientation based on runtime configuration variable
       0=Portrait default — Can be changed dynamically later
       This allows UI to flip depending on user preference or wrist use */
    display.setRotation(screenRotation);

    display.clear(LIGHTGREY);
    display.setTextColor(BLACK);
    display.setTextDatum(CC_DATUM);
    display.setFont(&Orbitron_Light_24); // High readability font
    display.setTextSize(1);              // Hardware scaler = 1 (native)
}

/* Wipes screen content only — layout state preserved */
void ScreenManager::clearScreen()
{
    display.clear(LIGHTGREY);
}

/* Draws base UI labels for home screen (battery header only) */
void ScreenManager::screenBackground()
{
    display.drawString("Batterie", 135 / 2, 190);
}

/* Refreshes battery zone only — avoids full redraw (saves power & flicker) */
void ScreenManager::upgradeScreen(uint8_t batteryLevel)
{
    display.fillRect(0, 205, 135, 30, LIGHTGREY); // UI clean area
    display.drawString(String(batteryLevel), 135 / 2, 220);
}

/* Channel screen refresh — dual-slot highlight (channel + battery) */
void ScreenManager::upgradeScreenChannel(int channel_number, uint8_t batteryLevel)
{
    display.fillRect(0, 35, 135, 30, YELLOW);
    display.fillRect(0, 205, 135, 30, YELLOW);
    display.drawString(String(channel_number), 135 / 2, 50);
    display.drawString(String(batteryLevel), 135 / 2, 220);
}

/* Channel selection layout (static) */
void ScreenManager::screenBackgroundChannel()
{
    display.drawString("Channel", 135 / 2, 20);
    display.drawString("Batterie", 135 / 2, 190);
}

/* ======================= INTENSITY UI ===========================
   Draws a temporary overlay box displaying vibration strength.
   Non-persistent — meant to fade as user scrolls.
============================================================== */
void ScreenManager::displayIntensity(uint8_t intensity)
{
    display.fillRect(0, 80, 135, 50, BLACK);
    display.setTextColor(WHITE);
    display.drawString("INTENSITY", 67, 90);
    display.drawString(String(intensity), 67, 110);
    display.setTextColor(BLACK); // Restore default
}

/* Power-off countdown overlay drawn during long-press */
void ScreenManager::drawPowerOffMessage(int time_screen)
{
    display.fillRect(0, 60, 135, 60, RED);
    display.setTextDatum(CC_DATUM);
    display.setFont(&Orbitron_Light_24);
    display.drawString("Power Off :", 67, 70);
    display.drawString(String(time_screen) + "s", 67, 90);
}

// ======================= MENU MANAGER IMPLEMENTATION =======================
// Handles configurable parameters (PWM ranges, boost logic, delays)

MenuManager::MenuManager(VibrationManager *vibration_manager) : vm(vibration_manager)
{
    initMenuItems();   // Load menu structure on boot
    selectedItem = -1; // Menu initially closed
}

/* Registers editable menu entries
   Each item contains: name + value pointer + constraints + step size */
void MenuManager::initMenuItems()
{
    items[0] = {"Intensity (0-255)", (int *)&vm->intensity, 0, 255, 10, false};
    items[1] = {"Auto Min (30-200)", (int *)&vm->minAuto, 30, 200, 5, false};
    items[2] = {"Auto Step (1-10)", (int *)&vm->autoStep, 1, 10, 1, false};
    items[3] = {"Auto Delay (s)", (int *)&vm->autoDelay, 10000, 120000, 10000, true};
    items[4] = {"EXIT", nullptr, 0, 0, 0, false};
    numItems = 5;
}

/* Opens menu — selection = first entry */
void MenuManager::enterMenu()
{
    if (selectedItem < 0)
    {
        selectedItem = 0;
        inSubMenu = false;
        drawMenu();
    }
}

/* Closes menu but does not update display directly */
void MenuManager::exitMenu()
{
    selectedItem = -1;
}

/* ================= MENU DRAW (MAIN VIEW) =================
   Called on every move or redraw — efficient zone repaint only
=========================================================== */
void MenuManager::drawMenu()
{
    display.clear(BLACK);
    display.setTextDatum(TL_DATUM);
    display.setFont(&fonts::Font2);
    display.setTextColor(WHITE);
    display.drawString("SETTINGS MENU", 10, 5);

    for (int i = 0; i < numItems; ++i)
    {
        int y = 30 + i * 20;

        // Selection highlight zone
        if (i == selectedItem)
        {
            display.fillRect(0, y, 135, 20, YELLOW);
            display.setTextColor(BLACK);
        }
        else
        {
            display.fillRect(0, y, 135, 20, BLACK);
            display.setTextColor(WHITE);
        }

        display.drawString(items[i].name, 10, y + 2);

        // Live parameter preview (disabled while editing submenu)
        if (items[i].value && !inSubMenu)
        {
            String valStr = items[i].is_time_ms ? String(*items[i].value / 1000) + "s" : // Convert ms->s visually
                                String(*items[i].value);

            display.drawString(valStr, 120 - display.textWidth(valStr), y + 2);
        }
    }
    display.setTextColor(BLACK);
}

/* ================= SUBMENU VIEW =================
   Full-screen isolated editor for one value
================================================== */
void MenuManager::drawSubMenu(const MenuItem &item)
{
    display.clear(TFT_DARKGRAY);
    display.setTextDatum(CC_DATUM);
    display.setFont(&Orbitron_Light_24);
    display.setTextColor(WHITE);
    display.drawString(item.name, 67, 30);

    display.setFont(&fonts::Font8);
    display.setTextColor(TFT_YELLOW);

    String valStr;
    if (item.value)
        valStr = item.is_time_ms ? String(*item.value / 1000) : String(*item.value);

    display.drawString(valStr, 67, 120);

    // UI hints for user navigation
    display.setFont(&fonts::Font2);
    display.setTextColor(TFT_CYAN);
    display.drawString("Scroll: Adjust | A: Save", 67, 220);

    display.setTextColor(TFT_LIGHTGREY);
    display.drawString("Min: " + String(item.min_val) + " | Max: " + String(item.max_val), 67, 180);
}

/* Scroll wheel = navigation between selectable settings */
void MenuManager::handleScrollNavigation(int16_t inc)
{
    selectedItem = (selectedItem + (inc > 0 ? 1 : -1) + numItems) % numItems;
    drawMenu();
}

/* Scroll = modify selected param inside submenu */
void MenuManager::handleSubMenuScroll(int16_t inc)
{
    if (!items[selectedItem].value)
        return;

    int step = items[selectedItem].step;
    if (abs(inc) > 10)
        step *= 5; // Acceleration factor

    int *val = items[selectedItem].value;
    *val = constrain(*val + (inc > 0 ? step : -step),
                     items[selectedItem].min_val,
                     items[selectedItem].max_val);

    // Live vibration update when editing intensity
    if (selectedItem == 0 && vm->state_vibration)
        analogWrite(vm->pin, vm->intensity);

    drawSubMenu(items[selectedItem]);
}

/* Called from main loop — routes scroll input */
void MenuManager::updateMenu(int16_t scroll_inc)
{
    if (!isInMenu())
        return;

    inSubMenu ? handleSubMenuScroll(scroll_inc)
              : (scroll_inc != 0 ? handleScrollNavigation(scroll_inc) : void());
}

/* Button A = ENTER / VALIDATE logic */
void MenuManager::handleButtonA()
{
    if (!isInMenu())
        return;

    if (inSubMenu)
    {
        inSubMenu = false;
        initMenuItems(); // Refresh pointers & reflected values
        drawMenu();
    }
    else
    {
        if (selectedItem == numItems - 1)
            exitMenu(); // EXIT option
        else if (items[selectedItem].value)
        {
            inSubMenu = true;
            drawSubMenu(items[selectedItem]);
        }
    }
}
