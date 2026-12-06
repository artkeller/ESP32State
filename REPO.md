```text
ESP32State/
├── library.json             # PlatformIO manifest
├── library.properties       # Arduino IDE manifest
├── platformio.ini           # Debug / release build environments
├── README.md                # Start here
├── CHANGELOG.md             # What changed in which version
├── AI-FRAMEWORK-PROMPT.md   # Give this to an AI assistant before it writes firmware with this library
├── CRA-EXEMPTION.md         # CRA applicability statement for downstream users
├── LICENSE                  # MIT
│
├── src/
│   ├── ESP32State.h             # Engine, logging configuration, ESP32State::HAL
│   ├── ESP32State.cpp           # Engine implementation
│   ├── README.md                # Source layout
│   │
│   ├── conditions/              # Ready-made rule sets
│   │   ├── ESP32State_Defaults.h    # Common reset & wake-up rules
│   │   └── ESP32State_PowerDown.h   # Apply and check a power-domain plan before sleep
│   │
│   └── variants/
│       └── ESP32State_Capabilities.h  # GENERATED capability guards
│
└── examples/
    ├── README.md
    ├── 01_HowDidIGetHere/
    │   └── 01_HowDidIGetHere.ino
    ├── 02_BootRulesFile/
    │   ├── 02_BootRulesFile.ino
    │   └── BootRules.h
    ├── 03_WhoWokeMe/
    │   ├── 03_WhoWokeMe.ino
    │   └── WakeRules.h
    ├── 04_FactoryResetButton/
    │   └── 04_FactoryResetButton.ino
    ├── 05_BootLoopBreaker/
    │   └── 05_BootLoopBreaker.ino
    ├── 06_BrownoutBackoff/
    │   └── 06_BrownoutBackoff.ino
    ├── 07_BlackBoxRecorder/
    │   ├── 07_BlackBoxRecorder.ino
    │   └── BlackBox.h
    ├── 08_DecisionMatrix/
    │   ├── 08_DecisionMatrix.ino
    │   ├── BootSource.h
    │   ├── Rules.h
    │   └── StartCatalog.h
    ├── 09_PreflightGates/
    │   └── 09_PreflightGates.ino
    └── 10_FieldDeviceReference/
        ├── 10_FieldDeviceReference.ino
        ├── BootCause.h
        ├── BootRecord.h
        └── BootRules.h
```
