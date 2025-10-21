#pragma once
#include <initguid.h>

#define SERVICE_NAME                    L"USBAccessMonitor"
#define SERVICE_DISPLAY_NAME            L"USB Access Monitor"
#define SERVICE_REGISTRY_PARAMS_PATH    L"SYSTEM\\CurrentControlSet\\Services\\USBAccessMonitor\\Parameters"
#define REGISTRY_VALUE_LOG_FILE         L"LogFile"
#define REGISTRY_VALUE_CONFIG_FILE      L"ConfigFile"
#define DEFAULT_LOG_FILE                L"C:\\Temp\\USBAccessEvents.log"
#define DEFAULT_CONFIG_FILE             L"C:\\Temp\\USBBlockList.txt"
#define WND_CLASS_NAME                  L"UsbAccessMonitorClass"

DEFINE_GUID(GUID_DEVINTERFACE_USB_DEVICE,
    0xA5DCBF10L, 0x6530, 0x11D2, 0x90, 0x1F, 0x00, 0xC0, 0x4F, 0xB9, 0x51, 0xED);
