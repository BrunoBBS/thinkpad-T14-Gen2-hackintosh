/*
 * Put the two Tiger Lake Thunderbolt DMA controllers (NHI, 8086:9A1B \_SB.PC00.TDM0 and 8086:9A1D TDM1)
 * in D3hot under macOS only. macOS has no driver for Tiger Lake Thunderbolt, so without this they stay
 * in D0 forever. USB-C still works: USB 3 is on TXHC (8086:9A13, has a driver) and DisplayPort Alt Mode
 * goes through the display engine, neither needs the DMA controllers.
 * Uses Lenovo's own config-space fields (DPME region, PMST = PMCSR power state at 0x84, PM cap at 0x80).
 * Windows/Linux don't run this (_OSI Darwin), and every reboot resets it.
 * \TDOF is also called from SSDT-WAK's _WAK after S3/S4 resume.
 */
DefinitionBlock ("", "SSDT", 2, "T14G2", "TDMAOff", 0x00000000)
{
    External (_SB_.PC00.TDM0, DeviceObj)
    External (_SB_.PC00.TDM0.PMST, FieldUnitObj)
    External (_SB_.PC00.TDM0.VDID, FieldUnitObj)
    External (_SB_.PC00.TDM1, DeviceObj)
    External (_SB_.PC00.TDM1.PMST, FieldUnitObj)
    External (_SB_.PC00.TDM1.VDID, FieldUnitObj)

    Method (TDOF, 0, Serialized)
    {
        If (_OSI ("Darwin"))
        {
            // Only touch a controller that is present (VDID reads 0xFFFFFFFF when it isn't)
            If (CondRefOf (\_SB.PC00.TDM0.PMST))
            {
                If ((\_SB.PC00.TDM0.VDID != 0xFFFFFFFF))
                {
                    \_SB.PC00.TDM0.PMST = 0x03
                }
            }

            If (CondRefOf (\_SB.PC00.TDM1.PMST))
            {
                If ((\_SB.PC00.TDM1.VDID != 0xFFFFFFFF))
                {
                    \_SB.PC00.TDM1.PMST = 0x03
                }
            }
        }
    }

    If (_OSI ("Darwin"))
    {
        Device (TDF1)
        {
            Name (_HID, "TDF10000")
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
            Method (_INI, 0, NotSerialized)
            {
                \TDOF ()
            }
        }
    }
}
