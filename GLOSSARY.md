# GaggiMate Custom Port

Custom hardware adaptation of GaggiMate for a 4.3-inch widescreen touchscreen and a component-assembled espresso controller.

## Language

**Display Unit**:
The touchscreen module mounted on the espresso machine that renders the user interface, hosts the web interface, and coordinates with the **Controller Unit**.
_Avoid_: screen, LCD board, head unit

**Controller Unit**:
The microcontroller module inside the espresso machine that reads boiler and pressure sensors and drives the heater, pump, and solenoid valve.
_Avoid_: main board, MCU, blackpill

**Pro Lego Build**:
A component-assembled **Controller Unit** configuration built from discrete off-the-shelf modules with full pressure-profiling capability.
_Avoid_: DIY kit, component build

**Widescreen Panel**:
The 4.3-inch 800×480 landscape touchscreen hardware used by the **Display Unit**.
_Avoid_: 4:3 screen, rectangular screen
