/*
 * ThinkPad T14 Gen 2, Brazilian (ABNT2) keyboard.
 * Lenovo's ABNT2 "/ ?" key sends the Right Ctrl scancode (e0 1d) instead of the ABNT2 Int'l 1 key (73)
 * (Linux xkb has a "br(thinkpad)" variant for the same reason).
 * VoodooPS2Keyboard: remap PS/2 e01d -> 73, which it sends to macOS as ADB 0x5E;
 * the "Brazilian - ABNT2" layout turns that into "/" and "?".
 * Keyboard device: \_SB.PC00.LPCB.KBD (_HID LEN0071 / PNP0303).
 */
DefinitionBlock ("", "SSDT", 2, "T14G2", "PS2K", 0x00000000)
{
    External (_SB_.PC00.LPCB.KBD_, DeviceObj)

    Name (_SB.PC00.LPCB.KBD.RMCF, Package ()
    {
        "Keyboard", Package ()
        {
            "Custom PS2 Map", Package ()
            {
                Package () {},
                "e01d=73"
            }
        }
    })
}
