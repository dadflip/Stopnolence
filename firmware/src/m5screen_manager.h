#ifndef SCREEN_MANAGER_H
#define SCREEN_MANAGER_H

#include <M5Unified.h>
#include <M5GFX.h>
#include "vibration_manager.h"

// ============================= MENU ITEM STRUCT =============================
// Represents a configurable item inside the settings menu.
// Example: intensity, auto-step, delay...
struct MenuItem
{
    const char *name; // Display name in menu
    int *value;       // Pointer to linked variable to modify
    int min_val;      // Minimum allowed value
    int max_val;      // Maximum allowed value
    int step;         // Increment when scrolling
    bool is_time_ms;  // If true → display value is interpreted in seconds
};

// ============================== MENU MANAGER ================================
class MenuManager
{
private:
    M5GFX &display = M5.Display; // Reference to global M5 Screen renderer
    VibrationManager *vm;        // Link to vibration control logic

    MenuItem items[5];      // Menu entries: adjustable settings + Exit
    int selectedItem = 0;   // Currently highlighted item
    int numItems = 0;       // Total number of menu items
    bool inSubMenu = false; // True if modifying value deeper in menu

    // Internal drawing methods
    void drawMenu();
    void drawSubMenu(const MenuItem &item);
    void handleScrollNavigation(int16_t inc);
    void handleSubMenuScroll(int16_t inc);

public:
    MenuManager(VibrationManager *vibration_manager);

    void initMenuItems(); // Create menu structure
    void updateMenu(int16_t scroll_inc);
    void handleButtonA(); // Validate / Enter submenu
    void enterMenu();     // Open menu
    void exitMenu();      // Close menu
    bool isInMenu() const { return selectedItem >= 0; }
};

// ============================== SCREEN MANAGER ==============================
class ScreenManager
{
private:
    M5GFX &display = M5.Display;
    uint8_t orientation = 0;

public:
    void initScreen();                     // ← plus de { ... } ici
    void setOrientation(uint16_t deg);
    
    void screenBackground();
    void screenBackgroundChannel();
    void clearScreen();                    // ← retiré inline

    void upgradeScreen(uint8_t batteryLevel);
    void upgradeScreenChannel(int channel_number, uint8_t batteryLevel);
    void displayIntensity(uint8_t intensity);
    void drawPowerOffMessage(int time_screen);
};


#endif // SCREEN_MANAGER_H
