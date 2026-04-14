#include "BleKeyboard.h"

#if defined(USE_NIMBLE)
#include <NimBLEDevice.h>
#include <NimBLEServer.h>
#include <NimBLEUtils.h>
#include <NimBLEHIDDevice.h>
#else
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include "BLE2902.h"
#include "BLEHIDDevice.h"
#endif // USE_NIMBLE
#include "HIDTypes.h"
#include <driver/adc.h>
#include "sdkconfig.h"

// Logging para el ESP32
#if defined(CONFIG_ARDUHAL_ESP_LOG)
  #include "esp32-hal-log.h"
  #define LOG_TAG ""
#else
  #include "esp_log.h"
  static const char* LOG_TAG = "BLEDevice";
#endif

// Report IDs para identificar tipos de informes de HID
#define KEYBOARD_ID 0x01
#define MEDIA_KEYS_ID 0x02

// Descriptor de informe HID, define el comportamiento del teclado y teclas multimedia
static const uint8_t _hidReportDescriptor[] = {
  USAGE_PAGE(1), 0x01,  // USAGE_PAGE (Generic Desktop Ctrls)
  USAGE(1), 0x06,       // USAGE (Keyboard)
  COLLECTION(1), 0x01,  // COLLECTION (Application)
  REPORT_ID(1), KEYBOARD_ID,   // REPORT_ID (1)
  USAGE_PAGE(1), 0x07,  // USAGE_PAGE (Kbrd/Keypad)
  USAGE_MINIMUM(1), 0xE0, // USAGE_MINIMUM (0xE0)
  USAGE_MAXIMUM(1), 0xE7, // USAGE_MAXIMUM (0xE7)
  LOGICAL_MINIMUM(1), 0x00, // LOGICAL_MINIMUM (0)
  LOGICAL_MAXIMUM(1), 0x01, // LOGICAL_MAXIMUM (1)
  REPORT_SIZE(1), 0x01, // REPORT_SIZE (1)
  REPORT_COUNT(1), 0x08, // REPORT_COUNT (8)
  HIDINPUT(1), 0x02,    // INPUT (Data,Var,Abs)
  REPORT_COUNT(1), 0x01,  // REPORT_COUNT (1) ; 1 byte reservado
  REPORT_SIZE(1), 0x08,   // REPORT_SIZE (8)
  HIDINPUT(1), 0x01,      // INPUT (Const,Array,Abs)
  REPORT_COUNT(1), 0x05,  // REPORT_COUNT (5) ; 5 bits para LEDs
  REPORT_SIZE(1), 0x01,   // REPORT_SIZE (1)
  USAGE_PAGE(1), 0x08,    // USAGE_PAGE (LEDs)
  USAGE_MINIMUM(1), 0x01, // USAGE_MINIMUM (0x01) ; Num Lock
  USAGE_MAXIMUM(1), 0x05, // USAGE_MAXIMUM (0x05) ; Kana
  HIDOUTPUT(1), 0x02,     // OUTPUT (Data,Var,Abs)
  REPORT_COUNT(1), 0x01,  // REPORT_COUNT (1) ; 3 bits de padding
  REPORT_SIZE(1), 0x03,   // REPORT_SIZE (3)
  HIDOUTPUT(1), 0x01,     // OUTPUT (Const,Array,Abs)
  REPORT_COUNT(1), 0x06,  // REPORT_COUNT (6) ; 6 bytes de teclas
  REPORT_SIZE(1), 0x08,   // REPORT_SIZE(8)
  LOGICAL_MINIMUM(1), 0x00, // LOGICAL_MINIMUM(0)
  LOGICAL_MAXIMUM(1), 0x65, // LOGICAL_MAXIMUM(0x65) ; 101 teclas
  USAGE_PAGE(1), 0x07, // USAGE_PAGE (Kbrd/Keypad)
  USAGE_MINIMUM(1), 0x00, // USAGE_MINIMUM (0)
  USAGE_MAXIMUM(1), 0x65, // USAGE_MAXIMUM (0x65)
  HIDINPUT(1), 0x00,      // INPUT (Data,Array,Abs)
  END_COLLECTION(0),      // END_COLLECTION

  // Media keys
  USAGE_PAGE(1), 0x0C,  // USAGE_PAGE (Consumer)
  USAGE(1), 0x01,       // USAGE (Consumer Control)
  COLLECTION(1), 0x01,  // COLLECTION (Application)
  REPORT_ID(1), MEDIA_KEYS_ID, // REPORT_ID (3)
  USAGE_PAGE(1), 0x0C,  // USAGE_PAGE (Consumer)
  LOGICAL_MINIMUM(1), 0x00, // LOGICAL_MINIMUM (0)
  LOGICAL_MAXIMUM(1), 0x01, // LOGICAL_MAXIMUM (1)
  REPORT_SIZE(1), 0x01, // REPORT_SIZE (1)
  REPORT_COUNT(1), 0x10, // REPORT_COUNT (16)
  USAGE(1), 0xB5,      // USAGE (Scan Next Track)
  USAGE(1), 0xB6,      // USAGE (Scan Previous Track)
  USAGE(1), 0xB7,      // USAGE (Stop)
  USAGE(1), 0xCD,      // USAGE (Play/Pause)
  USAGE(1), 0xE2,      // USAGE (Mute)
  USAGE(1), 0xE9,      // USAGE (Volume Increment)
  USAGE(1), 0xEA,      // USAGE (Volume Decrement)
  HIDINPUT(1), 0x02,   // INPUT (Data,Var,Abs)
  END_COLLECTION(0)    // END_COLLECTION
};

// Constructor para la clase BleKeyboard
BleKeyboard::BleKeyboard(std::string deviceName, std::string deviceManufacturer, uint8_t batteryLevel) 
    : hid(0), deviceName(deviceName), deviceManufacturer(deviceManufacturer), batteryLevel(batteryLevel) {}

// Inicialización del dispositivo
void BleKeyboard::begin(void) {
	BLEDevice::init(deviceName);
  	BLEServer* pServer = BLEDevice::createServer();
  	pServer->setCallbacks(this);
	hid->manufacturer()->setValue(deviceManufacturer);
  
  inputKeyboard = hid->inputReport(KEYBOARD_ID);
  outputKeyboard = hid->outputReport(KEYBOARD_ID);
  inputMediaKeys = hid->inputReport(MEDIA_KEYS_ID);

  outputKeyboard->setCallbacks(this);
  hid->pnp(0x02, vid, pid, version);
  hid->hidInfo(0x00, 0x01);

#if defined(USE_NIMBLE)
  BLEDevice::setSecurityAuth(true, true, true);
#else
  BLESecurity* pSecurity = new BLESecurity();
  pSecurity->setAuthenticationMode(ESP_LE_AUTH_REQ_SC_MITM_BOND);
#endif 

  hid->reportMap((uint8_t*)_hidReportDescriptor, sizeof(_hidReportDescriptor));
  hid->startServices();

  onStarted(pServer);

  advertising = pServer->getAdvertising();
  advertising->setAppearance(HID_KEYBOARD);
  advertising->addServiceUUID(hid->hidService()->getUUID());
  advertising->setScanResponse(false);
  advertising->start();
  hid->setBatteryLevel(batteryLevel);

  ESP_LOGD(LOG_TAG, "Advertising started!");
}

void BleKeyboard::sendReport(KeyReport* keys) {
  if (isConnected()) {
    inputKeyboard->setValue((uint8_t*)keys, sizeof(KeyReport));
    inputKeyboard->notify();
#if defined(USE_NIMBLE)
    delay_ms(_delay_ms);
#endif
  }
}

void BleKeyboard::sendReport(MediaKeyReport* keys) {
  if (isConnected()) {
    inputMediaKeys->setValue((uint8_t*)keys, sizeof(MediaKeyReport));
    inputMediaKeys->notify();
#if defined(USE_NIMBLE)
    delay_ms(_delay_ms);
#endif
  }
}

// Tabla ASCII para caracteres
extern const uint8_t _asciimap[128] PROGMEM;

#define SHIFT 0x80
const uint8_t _asciimap[128] = {
  0x00,             // NUL
  0x00,             // SOH
  0x00,             // STX
  0x00,             // ETX
  0x00,             // EOT
  0x00,             // ENQ
  0x00,             // ACK
  0x00,             // BEL
  0x2a,             // BS	Backspace
  0x2b,             // TAB	Tab
  0x28,             // LF	Enter
  // Rest of ASCII map
};
