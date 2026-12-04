/*
 * Backlight device for macOS on ThinkPad T14 Gen 2 (Tiger Lake, iGPU at \_SB.PC00.GFX0).
 * Dortania-style "Coffee Lake and newer" PNLF: _UID 0x13, no register writes;
 * the graphics kext (WhateverXe) drives the backlight itself.
 */
DefinitionBlock ("", "SSDT", 2, "T14G2", "PNLF", 0x00000000)
{
    External (_SB_.PC00.GFX0, DeviceObj)

    Scope (_SB.PC00.GFX0)
    {
        Device (PNLF)
        {
            Name (_HID, EisaId ("APP0002"))
            Name (_CID, "backlight")
            Name (_UID, 0x13)
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin"))
                {
                    Return (0x0B)
                }
                Return (Zero)
            }
        }
    }
}
