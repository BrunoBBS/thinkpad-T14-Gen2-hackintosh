/*
 * Instant-wake fix for ThinkPad T14 Gen 2 (Tiger Lake).
 * \GPRW is renamed to XPRW by an OpenCore ACPI patch (4750525702 -> 5850525702, DSDT, count 1).
 * Under macOS, devices on GPE 0x6D (GLAN Ethernet, XDCI, HDAS audio) report sleep state 0,
 * so they cannot wake the machine right after it goes to sleep. Other OSes get the original method.
 * Based on Dortania's SSDT-GPRW.
 */
DefinitionBlock ("", "SSDT", 2, "T14G2", "GPRW", 0x00000000)
{
    External (XPRW, MethodObj)

    Method (GPRW, 2, NotSerialized)
    {
        If (_OSI ("Darwin"))
        {
            If ((0x6D == Arg0))
            {
                Return (Package (0x02) { 0x6D, Zero })
            }
        }

        Return (XPRW (Arg0, Arg1))
    }
}
