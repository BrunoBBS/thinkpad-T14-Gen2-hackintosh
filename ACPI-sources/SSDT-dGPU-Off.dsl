/*
 * Power off the NVIDIA MX450 (10DE:1F9C, \_SB.PC00.RP09.PEGP) under macOS only.
 * macOS has no driver for it; left on, it wastes power and blocks deep package C-states.
 * PEGP._OFF is Lenovo's own method (HgRpSsdt): calls \_SB.PC00.HGOF (link down, reset, power gate).
 * Based on Dortania's SSDT-dGPU-Off / NoHybGfx sample.
 */
DefinitionBlock ("", "SSDT", 2, "T14G2", "dGPUOff", 0x00000000)
{
    External (_SB_.PC00.RP09.PEGP._OFF, MethodObj)

    If (_OSI ("Darwin"))
    {
        Device (NHG1)
        {
            Name (_HID, "NHG10000")
            Method (_STA, 0, NotSerialized)
            {
                Return (0x0F)
            }
            Method (_INI, 0, NotSerialized)
            {
                If (CondRefOf (\_SB.PC00.RP09.PEGP._OFF))
                {
                    \_SB.PC00.RP09.PEGP._OFF ()
                }
            }
        }
    }
}
