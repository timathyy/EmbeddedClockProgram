SET PATH=C:\ProgramData\KEIL\ARM\ARMCC\Bin;c:\Users\ASUS\AppData\Roaming\Code\User\globalStorage\github.copilot-chat\debugCommand;c:\Users\ASUS\AppData\Roaming\Code\User\globalStorage\github.copilot-chat\copilotCli;C:\Program Files\Microsoft\jdk-25.0.3.9-hotspot\bin;C:\Windows\system32;C:\Windows;C:\Windows\System32\Wbem;C:\Windows\System32\WindowsPowerShell\v1.0\;C:\Windows\System32\OpenSSH\;C:\Program Files (x86)\NVIDIA Corporation\PhysX\Common;C:\Program Files\dotnet\;C:\Program Files\NVIDIA Corporation\NVIDIA App\NvDLISR;C:\Program Files\Microsoft VS Code\bin;C:\Program Files\Microsoft VS Code;C:\ProgramData\IDETools\iverilog\bin;C:\ProgramData\IDETools\iverilog\gtkwave\bin;C:\Program Files\Git\cmd;C:\Users\ASUS\AppData\Local\Microsoft\WindowsApps;C:\Users\ASUS\AppData\Local\GitHubDesktop\bin;C:\Program Files\JetBrains\CLion 2026.1\bin;C:\Program Files\JetBrains\PyCharm 2026.1\bin;C:\ProgramData\IDETools\iverilog\bin;C:\ProgramData\IDETools\iverilog\gtkwave\bin;C:\Program Files\JetBrains\IntelliJ IDEA 2026.1.2\bin
SET ARMCC5_ASMOPT=--diag_suppress=9931
SET ARMCC5_CCOPT=--diag_suppress=9931
SET ARMCC5_LINKOPT=--diag_suppress=9931
SET CPU_TYPE=TM4C1294NCPDT
SET CPU_VENDOR=Texas Instruments
SET UV2_TARGET=Target 1
SET CPU_CLOCK=0x00B71B00
"C:\ProgramData\KEIL\ARM\ARMCC\Bin\ArmCC" --Via ".\objects\main.__i"
"C:\ProgramData\KEIL\ARM\ARMCC\Bin\ArmAsm" --Via ".\objects\startup_tm4c129._ia"
"C:\ProgramData\KEIL\ARM\ARMCC\Bin\ArmCC" --Via ".\objects\system_tm4c129.__i"
"C:\ProgramData\KEIL\ARM\ARMCC\Bin\ArmLink" --Via ".\Objects\exp1.lnp"
"C:\ProgramData\KEIL\ARM\ARMCC\Bin\fromelf.exe" ".\Objects\exp1.axf" --i32combined --output ".\Objects\exp1.hex"
