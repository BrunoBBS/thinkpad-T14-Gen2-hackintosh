/*
 * EC read/write helpers for YogaSMC on the ThinkPad T14 Gen 2 (Intel).
 * YogaSMC enables EC read (fan RPM) and write (fan level, register 0x2F HFSP)
 * only when these methods exist on the EC device.
 * Based on YogaSMC's SSDTSample/SSDT-ECRW.dsl (RehabMan's battery-patch helpers),
 * path changed to \_SB.PC00.LPCB.EC. Loaded only under macOS.
 */
DefinitionBlock ("", "SSDT", 2, "T14G2", "ECRW", 0x00001000)
{
    External (_SB_.PC00.LPCB.EC__, DeviceObj)

    Scope (_SB.PC00.LPCB.EC)
    {
        Method (RE1B, 1, NotSerialized)
        {
            OperationRegion (ERAM, EmbeddedControl, Arg0, One)
            Field (ERAM, ByteAcc, NoLock, Preserve)
            {
                BYTE,   8
            }

            Return (BYTE)
        }

        Method (RECB, 2, Serialized)
        {
            Arg1 = ((Arg1 + 0x07) >> 0x03)
            Name (TEMP, Buffer (Arg1) {})
            Arg1 += Arg0
            Local0 = Zero
            While ((Arg0 < Arg1))
            {
                TEMP [Local0] = RE1B (Arg0)
                Arg0++
                Local0++
            }

            Return (TEMP)
        }

        Method (WE1B, 2, NotSerialized)
        {
            OperationRegion (ERAM, EmbeddedControl, Arg0, One)
            Field (ERAM, ByteAcc, NoLock, Preserve)
            {
                BYTE,   8
            }

            BYTE = Arg1
        }

        Method (WECB, 3, Serialized)
        {
            Arg1 = ((Arg1 + 0x07) >> 0x03)
            Name (TEMP, Buffer (Arg1) {})
            TEMP = Arg2
            Arg1 += Arg0
            Local0 = Zero
            While ((Arg0 < Arg1))
            {
                WE1B (Arg0, DerefOf (TEMP [Local0]))
                Arg0++
                Local0++
            }
        }
    }
}
