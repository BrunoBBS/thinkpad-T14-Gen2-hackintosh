/*
 * Keep the NVIDIA MX450 off after S3/S4 wake (ThinkPad T14 Gen 2, Tiger Lake).
 * The firmware's _WAK sends a Bus Check to \_SB.PC00.RP09 (the dGPU's root port) and the resume path
 * powers the dGPU back up, undoing SSDT-dGPU-Off (which only runs once, at boot).
 * \_WAK is renamed to ZWAK by an OpenCore ACPI patch (DSDT, 5F57414B09 -> 5A57414B09, count 1).
 * This _WAK runs the original for every OS, then, under macOS only, calls Lenovo's PEGP._OFF again.
 * PEGP._OFF -> \_SB.PC00.HGOF, which returns early if the dGPU is already off, so a second call is harmless.
 * Also re-disables the SD reader's link (\SDOF from SSDT-SDCard-Off) and puts the Thunderbolt DMA
 * controllers back in D3hot (\TDOF from SSDT-TBTDMA-Off) if those SSDTs are loaded.
 * Load this SSDT in every config that has the ZWAK patch: without it the DSDT has no _WAK.
 */
DefinitionBlock ("", "SSDT", 2, "T14G2", "WAK", 0x00000000)
{
    External (ZWAK, MethodObj)
    External (_SB_.PC00.RP09.PEGP._OFF, MethodObj)
    External (SDOF, MethodObj)
    External (TDOF, MethodObj)

    Method (_WAK, 1, Serialized)
    {
        Local0 = ZWAK (Arg0)

        If (_OSI ("Darwin"))
        {
            If (((Arg0 == 0x03) || (Arg0 == 0x04)))
            {
                If (CondRefOf (\_SB.PC00.RP09.PEGP._OFF))
                {
                    \_SB.PC00.RP09.PEGP._OFF ()
                }

                If (CondRefOf (\SDOF))
                {
                    \SDOF ()
                }

                If (CondRefOf (\TDOF))
                {
                    \TDOF ()
                }
            }
        }

        Return (Local0)
    }
}
