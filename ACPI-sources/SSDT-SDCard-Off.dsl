/*
 * Disable the Genesys GL9750 SD card reader (17A0:9750, \_SB.PC00.RP08.PXSX) under macOS only.
 * macOS has no driver for it, so it would sit in D0 unmanaged. RP08 has no ACPI power resource
 * (no _PR0/_PR3, no GPIO power gate), so instead this sets Link Disable (LNKCTL bit 4, config
 * offset 0x50) on the root port. The link drops before macOS scans PCI, so the reader is never
 * enumerated. Windows/Linux don't run this (_OSI Darwin), and any reboot resets the bit.
 * \SDOF is also called from SSDT-WAK's _WAK after S3/S4 resume.
 */
DefinitionBlock ("", "SSDT", 2, "T14G2", "SDCdOff", 0x00000000)
{
    External (_SB_.PC00.RP08, DeviceObj)
    External (_SB_.PC00.RP08.PXCS, OpRegionObj)

    Scope (\_SB.PC00.RP08)
    {
        // Same ECAM window the DSDT uses for this root port (PXCS); ByteAcc keeps the write to LNKCTL's low byte
        Field (PXCS, ByteAcc, NoLock, Preserve)
        {
            Offset (0x50),
                ,   4,
            SDLD,   1
        }
    }

    Method (SDOF, 0, Serialized)
    {
        If (_OSI ("Darwin"))
        {
            \_SB.PC00.RP08.SDLD = One
        }
    }

    If (_OSI ("Darwin"))
    {
        Device (SDC1)
        {
            Name (_HID, "SDC10000")
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
            Method (_INI, 0, NotSerialized)
            {
                \SDOF ()
            }
        }
    }
}
