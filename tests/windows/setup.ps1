# Runs once in the new Windows: lets the tests in, and keeps it quiet. Defender stays on, as on a real computer.
New-Item -ItemType Directory -Force C:\test | Out-Null
Start-Transcript C:\test\setup.log
Start-Process msiexec -Wait -ArgumentList "/i $PSScriptRoot\openssh.msi /qn ADDLOCAL=Server"
New-Item -ItemType Directory -Force C:\ProgramData\ssh | Out-Null
Copy-Item "$PSScriptRoot\key.pub" C:\ProgramData\ssh\administrators_authorized_keys
icacls C:\ProgramData\ssh\administrators_authorized_keys /inheritance:r /grant "*S-1-5-32-544:F" /grant "*S-1-5-18:F"
New-NetFirewallRule -Name liftoff-ssh -DisplayName ssh -Direction Inbound -Protocol TCP -LocalPort 22 -Action Allow
Set-Service sshd -StartupType Automatic; Restart-Service sshd
foreach ($d in (Get-Volume | Where-Object DriveLetter).DriveLetter) { if (Test-Path "${d}:\viogpudo\w11\amd64\viogpudo.inf") { pnputil /add-driver "${d}:\viogpudo\w11\amd64\viogpudo.inf" /install } }
Set-Service wuauserv -StartupType Disabled; Stop-Service wuauserv -Force
powercfg /change monitor-timeout-ac 0; powercfg /change standby-timeout-ac 0
Stop-Transcript
"ready" | Out-File C:\test\ready
