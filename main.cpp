#include <Arduino.h>
#include <stdint.h>
#include <esp_arduino_version.h>

// ==========================================
// 1. Конфігурація
// ==========================================

struct Config {
    static constexpr uint8_t LED_PIN = 48;
    static constexpr uint8_t BTN_PIN = 2;

    static constexpr uint32_t BLINK_MS = 500;
    static constexpr uint32_t DEBOUNCE_MS = 50;

    static constexpr uint32_t BAUD_RATE = 115200;
    static constexpr uint32_t LOOP_COUNT = 1000;

    static constexpr uint8_t BRIGHTNESS = 50;
    static constexpr uint8_t COLOR_OFF = 0;
};

// ==========================================
// 2. Стани світлодіода
// ==========================================

enum class LedState : uint8_t {
    Off,
    On
};

// ==========================================
// 3. Режими роботи
// ==========================================

enum class LedMode : uint8_t {
    Blink,
    AlwaysOn,
    AlwaysOff
};

// ==========================================
// 4. Клас світлодіода
// ==========================================

class Led {
private:
    LedState state = LedState::Off;

public:
    void init() {
        pinMode(Config::LED_PIN, OUTPUT);
        set(LedState::Off);
    }

    void set(LedState newState) {
        state = newState;

        const uint8_t red =
            (state == LedState::On)
            ? Config::BRIGHTNESS
            : Config::COLOR_OFF;

#if ESP_ARDUINO_VERSION_MAJOR >= 3
        rgbLedWrite(
            Config::LED_PIN,
            red,
            Config::COLOR_OFF,
            Config::COLOR_OFF
        );
#else
        neopixelWrite(
            Config::LED_PIN,
            red,
            Config::COLOR_OFF,
            Config::COLOR_OFF
        );
#endif
    }

    void toggle() {
        set(state == LedState::On
            ? LedState::Off
            : LedState::On);
    }
};

// ==========================================
// 5. Переривання кнопки
// ==========================================

volatile bool buttonEvent = false;

void IRAM_ATTR onButton() {
    buttonEvent = true;
}

// ==========================================
// 6. Обробка кнопки та антидребезг
// ==========================================

bool buttonPressed(uint32_t now) {
    static uint32_t lastChange = 0;
    static bool checking = false;
    static bool stablePressed = false;

    noInterrupts();
    const bool event = buttonEvent;
    buttonEvent = false;
    interrupts();

    if (event) {
        lastChange = now;
        checking = true;
    }

    if (checking &&
        now - lastChange >= Config::DEBOUNCE_MS) {

        checking = false;

        const bool pressed =
            digitalRead(Config::BTN_PIN) == LOW;

        if (pressed != stablePressed) {
            stablePressed = pressed;
            return pressed;
        }
    }

    return false;
}

// ==========================================
// 7. Об'єкт LED
// ==========================================

Led& getLed() {
    static Led led;
    return led;
}

// ==========================================
// 8. Ініціалізація
// ==========================================

void setup() {
    Serial.begin(Config::BAUD_RATE);

    getLed().init();

    pinMode(Config::BTN_PIN, INPUT_PULLUP);

    attachInterrupt(
        digitalPinToInterrupt(Config::BTN_PIN),
        onButton,
        CHANGE
    );

    Serial.println("Mode: BLINK");
}

// ==========================================
// 9. Головний цикл Superloop
// ==========================================

void loop() {
    const uint32_t startUs = micros();
    const uint32_t now = millis();

    static LedMode mode = LedMode::Blink;
    static uint32_t lastBlink = 0;

    static uint32_t counter = 0;
    static uint64_t totalTime = 0;

    Led& led = getLed();

    // Обробка натискання кнопки

    if (buttonPressed(now)) {

        switch (mode) {

            case LedMode::Blink:
                mode = LedMode::AlwaysOn;
                led.set(LedState::On);
                Serial.println("Mode: ON");
                break;

            case LedMode::AlwaysOn:
                mode = LedMode::AlwaysOff;
                led.set(LedState::Off);
                Serial.println("Mode: OFF");
                break;

            case LedMode::AlwaysOff:
                mode = LedMode::Blink;
                lastBlink = now;
                led.set(LedState::On);
                Serial.println("Mode: BLINK");
                break;
        }
    }

    // Неблокуюче блимання

    if (mode == LedMode::Blink &&
        now - lastBlink >= Config::BLINK_MS) {

        lastBlink = now;
        led.toggle();
    }

    // Вимірювання часу виконання

    totalTime += micros() - startUs;
    ++counter;

    if (counter >= Config::LOOP_COUNT) {

        const float average =
            static_cast<float>(totalTime) / counter;

        Serial.print("Average loop: ");
        Serial.print(average, 2);
        Serial.println(" us");

        counter = 0;
        totalTime = 0;
    }
}
