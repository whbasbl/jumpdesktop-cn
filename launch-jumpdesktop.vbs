' Jump Desktop CN - Windows One-Click Silent Launcher
' 1) Ensures the independent node.exe localization daemon is running first.
' 2) Launches official JumpClient.exe suspended, injects jumpdesktop_zh.dll
'    before Qt initializes (zero flicker, zero official file modification),
'    and resumes JumpClient.exe.
'
' Optional flags:
'   /daemon-only   Only start the background auto-injection daemon.

Option Explicit
Dim sh, fso, wmi, procs, home, pf, pf86, localApp
Dim baseDir, daemonScript, nodeExe, injectorExe, dllPath, jumpExe
Dim daemonOnly, extraArgs, i, regVal, m

Set sh = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")

home = sh.ExpandEnvironmentStrings("%USERPROFILE%")
pf = sh.ExpandEnvironmentStrings("%ProgramFiles%")
pf86 = sh.ExpandEnvironmentStrings("%ProgramFiles(x86)%")
localApp = sh.ExpandEnvironmentStrings("%LOCALAPPDATA%")

baseDir = fso.GetParentFolderName(WScript.ScriptFullName)
daemonScript = baseDir & "\index.js"
injectorExe = baseDir & "\injector.exe"
If Not fso.FileExists(injectorExe) Then injectorExe = baseDir & "\dist\injector.exe"
dllPath = baseDir & "\jumpdesktop_zh.dll"
If Not fso.FileExists(dllPath) Then dllPath = baseDir & "\dist\jumpdesktop_zh.dll"

nodeExe = pf & "\nodejs\node.exe"
If Not fso.FileExists(nodeExe) Then
  If fso.FileExists(pf86 & "\nodejs\node.exe") Then
    nodeExe = pf86 & "\nodejs\node.exe"
  ElseIf fso.FileExists(localApp & "\Programs\nodejs\node.exe") Then
    nodeExe = localApp & "\Programs\nodejs\node.exe"
  Else
    nodeExe = "node.exe"
  End If
End If

daemonOnly = False
extraArgs = ""
For i = 0 To WScript.Arguments.Count - 1
  If LCase(WScript.Arguments(i)) = "/daemon-only" Then
    daemonOnly = True
  Else
    extraArgs = extraArgs & " """ & WScript.Arguments(i) & """"
  End If
Next

' 1. Start background daemon via independent node.exe if not already running
Set wmi = GetObject("winmgmts:\\.\root\cimv2")
Set procs = wmi.ExecQuery("SELECT ProcessId FROM Win32_Process WHERE Name = 'node.exe' AND CommandLine LIKE '%jumpdesktop-cn%index.js%'")
If procs.Count = 0 And fso.FileExists(daemonScript) Then
  sh.Run """" & nodeExe & """ """ & daemonScript & """", 0, False
End If

If daemonOnly Then WScript.Quit 0

' 2. Locate official JumpClient.exe (registry first, then common paths)
jumpExe = ""
On Error Resume Next
regVal = sh.RegRead("HKCU\SOFTWARE\Classes\jump\shell\open\command\")
If Err.Number = 0 And Len(regVal) > 0 Then
  Dim pos
  pos = InStr(1, regVal, "JumpClient.exe", vbTextCompare)
  If pos > 0 Then
    jumpExe = Trim(Replace(Left(regVal, pos + 13), """", ""))
  End If
End If
Err.Clear
On Error GoTo 0

If Not fso.FileExists(jumpExe) Then
  Dim cands, c
  cands = Array( _
    "D:\Programs\Phase Five Systems\Jump Desktop\JumpClient.exe", _
    pf & "\Phase Five Systems\Jump Desktop\JumpClient.exe", _
    pf86 & "\Phase Five Systems\Jump Desktop\JumpClient.exe", _
    localApp & "\Programs\Jump Desktop\JumpClient.exe" _
  )
  For Each c In cands
    If fso.FileExists(c) Then
      jumpExe = c
      Exit For
    End If
  Next
End If

If Not fso.FileExists(jumpExe) Then
  MsgBox "Jump Desktop (JumpClient.exe) was not found. Please install Jump Desktop or set jumpClientPath in config.json.", vbExclamation, "Jump Desktop CN"
  WScript.Quit 1
End If

' 3. If JumpClient.exe is already running, let daemon handle hot-injection and focus window;
'    otherwise launch suspended -> inject -> resume for zero-flicker first-frame Chinese.
Set procs = wmi.ExecQuery("SELECT ProcessId FROM Win32_Process WHERE Name = 'JumpClient.exe'")
If procs.Count = 0 And fso.FileExists(injectorExe) And fso.FileExists(dllPath) Then
  Dim cmd
  cmd = """" & injectorExe & """ --launch """ & jumpExe & """ """ & dllPath & """"
  If Len(extraArgs) > 0 Then cmd = cmd & " --" & extraArgs
  sh.Run cmd, 0, False
Else
  sh.CurrentDirectory = fso.GetParentFolderName(jumpExe)
  sh.Run """" & jumpExe & """" & extraArgs, 1, False
End If
