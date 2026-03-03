# Thingsboard OTA Update Guide

This project demonstrates how to perform Over-The-Air (OTA) updates for IoT devices using Thingsboard.

## Overview

OTA (Over-The-Air) updates allow you to remotely update device firmware without physical access. This project uses Thingsboard as the platform to manage and distribute firmware updates.

## Prerequisites

- Thingsboard server (cloud or self-hosted)
- Device with WiFi connectivity
- PlatformIO IDE
- Arduino-compatible microcontroller (ESP32, ESP8266, etc.)
- Thingsboard API access credentials

## Getting Started

### 1. Setup Thingsboard

#### Create a Device in Thingsboard
1. Log in to your Thingsboard instance
2. Navigate to **Devices** section
3. Click **+ Create new device**
4. Enter device name and select device profile
5. Copy the device credentials (Access Token or Client ID/Username)

#### Configure Firmware Repository
1. Go to **OTA Updates** section
2. Click **+ New OTA Update**
3. Upload your firmware binary file
4. Set the firmware version and target device/profile
5. Enable the OTA update package

### 2. Build the Project

```bash
platformio run --environment <your-environment>
```

### 3. Initial Device Upload

Flash the compiled firmware to your device:

```bash
platformio run --target upload --environment <your-environment>
```

## OTA Update Process

### How OTA Updates Work

1. **Check for Updates**: Device connects to Thingsboard periodically
2. **Download Firmware**: If a new version is available, device downloads it
3. **Verify**: Device verifies firmware integrity and signature
4. **Install**: Device installs new firmware and reboots
5. **Confirm**: Device confirms successful update to Thingsboard

### Configuration in Code

The firmware connects to Thingsboard using:
- **Device Access Token** or credentials from step 1
- **MQTT Protocol** (default) or HTTP
- **Update Check Interval** - how often to check for new firmware

Example configuration in `src/main.cpp`:

```cpp
// Thingsboard connection details
const char* THINGSBOARD_SERVER = "your-thingsboard-url.com";
const char* THINGSBOARD_TOKEN = "your-device-access-token";

// OTA update interval (in seconds)
#define OTA_CHECK_INTERVAL 3600  // Check every hour
```

### Device Side OTA Update Flow

```
Device Startup
       ↓
Connect to Thingsboard
       ↓
Request Firmware Version
       ↓
Compare with Current Version
       ↓
New Version Available?
  ├─ YES → Download Firmware
  │          ↓
  │        Verify Signature
  │          ↓
  │        Install & Reboot
  │          ↓
  │        Confirm Update
  │
  └─ NO → Continue Normal Operation
```

## Manual OTA Update Trigger

### Via Thingsboard Web Interface

1. Go to **OTA Updates** section
2. Select your device
3. Choose the firmware version to install
4. Click **Assign OTA Update**
5. Monitor the update progress in the device details

### Via Thingsboard API

```bash
curl -X POST "https://your-thingsboard-url.com/api/device/{deviceId}/fw?accessToken={token}" \
  -H "Content-Type: application/json" \
  -d '{
    "fwCheckIntervalMs": 3600000,
    "fwStateCheckIntervalMs": 60000
  }'
```

## Troubleshooting

### Device Not Checking for Updates

- Verify device is connected to Thingsboard
- Check device has internet connectivity
- Verify Access Token is correct
- Check firewall rules allow MQTT/HTTP traffic

### Update Download Fails

- Verify firmware file is uploaded correctly in Thingsboard
- Check available device storage space
- Ensure stable network connection during download
- Monitor device logs for error messages

### Update Verification Failed

- Firmware checksum may be corrupted during download
- Try update again with stable connection
- Check firmware file integrity in Thingsboard

### Device Stuck in Update Loop

- Revert to previous working firmware manually
- Check firmware version compatibility
- Verify firmware is compatible with device hardware

## Security Considerations

1. **Authenticate**: Always use valid credentials
2. **Encrypt Connection**: Use MQTT over TLS
3. **Verify Firmware**: Enable firmware signature verification
4. **Access Control**: Restrict OTA update permissions in Thingsboard
5. **Logging**: Monitor all OTA update activities

## Project Structure

```
.
├── src/
│   └── main.cpp          # Main firmware code with OTA handler
├── include/              # Header files
├── lib/                  # Library dependencies
├── platformio.ini        # PlatformIO configuration
└── README.md            # This file
```

## Additional Resources

- [Thingsboard OTA Updates Documentation](https://thingsboard.io/docs/user-guide/ota-updates/)
- [PlatformIO Documentation](https://docs.platformio.org/)
- [Arduino OTA Library](https://github.com/esp8266/Arduino/tree/master/libraries/ArduinoOTA)
- [MQTT Protocol](https://mqtt.org/)

## Support

For issues and questions:
1. Check Thingsboard logs at **System → Event Logs**
2. Review device firmware logs
3. Verify network connectivity
4. Check Thingsboard OTA Updates documentation

## License

This project is provided as-is for OTA update implementation reference.
