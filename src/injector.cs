// Jump Desktop CN - Lightweight Windows x64 DLL Injector & Suspended Launcher
// Compiled with Windows built-in .NET Framework 4 csc.exe (zero external dependencies).

using System;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

internal static class Program
{
    private const uint PROCESS_CREATE_THREAD = 0x0002;
    private const uint PROCESS_QUERY_INFORMATION = 0x0400;
    private const uint PROCESS_VM_OPERATION = 0x0008;
    private const uint PROCESS_VM_WRITE = 0x0020;
    private const uint PROCESS_VM_READ = 0x0010;

    private const uint MEM_COMMIT = 0x1000;
    private const uint MEM_RESERVE = 0x2000;
    private const uint MEM_RELEASE = 0x8000;
    private const uint PAGE_READWRITE = 0x04;

    private const uint CREATE_SUSPENDED = 0x00000004;
    private const uint CREATE_NEW_PROCESS_GROUP = 0x00000200;
    private const uint CREATE_BREAKAWAY_FROM_JOB = 0x01000000;
    private const uint INFINITE = 0xFFFFFFFF;

    private const uint TH32CS_SNAPMODULE = 0x00000008;
    private const uint TH32CS_SNAPMODULE32 = 0x00000010;

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct STARTUPINFO
    {
        public int cb;
        public string lpReserved;
        public string lpDesktop;
        public string lpTitle;
        public int dwX;
        public int dwY;
        public int dwXSize;
        public int dwYSize;
        public int dwXCountChars;
        public int dwYCountChars;
        public int dwFillAttribute;
        public int dwFlags;
        public short wShowWindow;
        public short cbReserved2;
        public IntPtr lpReserved2;
        public IntPtr hStdInput;
        public IntPtr hStdOutput;
        public IntPtr hStdError;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct PROCESS_INFORMATION
    {
        public IntPtr hProcess;
        public IntPtr hThread;
        public uint dwProcessId;
        public uint dwThreadId;
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct MODULEENTRY32W
    {
        public uint dwSize;
        public uint th32ModuleID;
        public uint th32ProcessID;
        public uint GlblcntUsage;
        public uint ProccntUsage;
        public IntPtr modBaseAddr;
        public uint modBaseSize;
        public IntPtr hModule;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)]
        public string szModule;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)]
        public string szExePath;
    }

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    private static extern bool CreateProcessW(
        string lpApplicationName,
        StringBuilder lpCommandLine,
        IntPtr lpProcessAttributes,
        IntPtr lpThreadAttributes,
        bool bInheritHandles,
        uint dwCreationFlags,
        IntPtr lpEnvironment,
        string lpCurrentDirectory,
        ref STARTUPINFO lpStartupInfo,
        out PROCESS_INFORMATION lpProcessInformation);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern uint ResumeThread(IntPtr hThread);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr OpenProcess(uint dwDesiredAccess, bool bInheritHandle, uint dwProcessId);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr VirtualAllocEx(IntPtr hProcess, IntPtr lpAddress, UIntPtr dwSize, uint flAllocationType, uint flProtect);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool VirtualFreeEx(IntPtr hProcess, IntPtr lpAddress, UIntPtr dwSize, uint dwFreeType);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool WriteProcessMemory(IntPtr hProcess, IntPtr lpBaseAddress, byte[] lpBuffer, UIntPtr nSize, out UIntPtr lpNumberOfBytesWritten);

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    private static extern IntPtr GetModuleHandleW(string lpModuleName);

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Ansi)]
    private static extern IntPtr GetProcAddress(IntPtr hModule, string procName);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr CreateRemoteThread(IntPtr hProcess, IntPtr lpThreadAttributes, UIntPtr dwStackSize, IntPtr lpStartAddress, IntPtr lpParameter, uint dwCreationFlags, out uint lpThreadId);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern uint WaitForSingleObject(IntPtr hHandle, uint dwMilliseconds);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool GetExitCodeThread(IntPtr hThread, out uint lpExitCode);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool CloseHandle(IntPtr hObject);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr CreateToolhelp32Snapshot(uint dwFlags, uint th32ProcessID);

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    private static extern bool Module32FirstW(IntPtr hSnapshot, ref MODULEENTRY32W lpme);

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    private static extern bool Module32NextW(IntPtr hSnapshot, ref MODULEENTRY32W lpme);

    private static bool IsDllLoaded(uint pid, string dllFileName)
    {
        IntPtr snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if (snap == IntPtr.Zero || snap == new IntPtr(-1))
        {
            return false;
        }
        try
        {
            MODULEENTRY32W me = new MODULEENTRY32W();
            me.dwSize = (uint)Marshal.SizeOf(typeof(MODULEENTRY32W));
            if (Module32FirstW(snap, ref me))
            {
                do
                {
                    if (string.Equals(me.szModule, dllFileName, StringComparison.OrdinalIgnoreCase))
                    {
                        return true;
                    }
                } while (Module32NextW(snap, ref me));
            }
            return false;
        }
        finally
        {
            CloseHandle(snap);
        }
    }

    private static bool InjectHandle(IntPtr hProcess, string fullDllPath, out string error)
    {
        error = null;
        byte[] bytes = Encoding.Unicode.GetBytes(fullDllPath + "\0");
        IntPtr remoteMem = VirtualAllocEx(hProcess, IntPtr.Zero, (UIntPtr)bytes.Length, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (remoteMem == IntPtr.Zero)
        {
            error = "VirtualAllocEx failed: " + Marshal.GetLastWin32Error();
            return false;
        }

        try
        {
            UIntPtr written;
            if (!WriteProcessMemory(hProcess, remoteMem, bytes, (UIntPtr)bytes.Length, out written))
            {
                error = "WriteProcessMemory failed: " + Marshal.GetLastWin32Error();
                return false;
            }

            IntPtr hKernel = GetModuleHandleW("kernel32.dll");
            IntPtr loadLibAddr = GetProcAddress(hKernel, "LoadLibraryW");
            if (loadLibAddr == IntPtr.Zero)
            {
                error = "GetProcAddress(LoadLibraryW) failed";
                return false;
            }

            uint tid;
            IntPtr hThread = CreateRemoteThread(hProcess, IntPtr.Zero, UIntPtr.Zero, loadLibAddr, remoteMem, 0, out tid);
            if (hThread == IntPtr.Zero)
            {
                error = "CreateRemoteThread failed: " + Marshal.GetLastWin32Error();
                return false;
            }

            try
            {
                uint wait = WaitForSingleObject(hThread, 15000);
                if (wait != 0)
                {
                    error = "Remote LoadLibraryW timed out: " + wait;
                    return false;
                }
                uint exitCode;
                GetExitCodeThread(hThread, out exitCode);
                if (exitCode == 0)
                {
                    error = "Remote LoadLibraryW returned NULL (failed to load DLL)";
                    return false;
                }
                return true;
            }
            finally
            {
                CloseHandle(hThread);
            }
        }
        finally
        {
            VirtualFreeEx(hProcess, remoteMem, UIntPtr.Zero, MEM_RELEASE);
        }
    }

    private static string QuoteArg(string arg)
    {
        if (string.IsNullOrEmpty(arg)) return "\"\"";
        if (arg.IndexOfAny(new[] { ' ', '\t', '"' }) < 0) return arg;
        return "\"" + arg.Replace("\"", "\\\"") + "\"";
    }

    private static int RunLaunch(string[] args)
    {
        if (args.Length < 3)
        {
            Console.Error.WriteLine("Usage: injector.exe --launch <exePath> <dllPath> [extraArgs...]");
            return 2;
        }

        string exePath = Path.GetFullPath(args[1]);
        string dllPath = Path.GetFullPath(args[2]);
        if (!File.Exists(exePath))
        {
            Console.Error.WriteLine("EXE not found: " + exePath);
            return 3;
        }
        if (!File.Exists(dllPath))
        {
            Console.Error.WriteLine("DLL not found: " + dllPath);
            return 4;
        }

        StringBuilder cmdLine = new StringBuilder();
        cmdLine.Append(QuoteArg(exePath));
        for (int i = 3; i < args.Length; i++)
        {
            if (i == 3 && args[i] == "--") continue;
            cmdLine.Append(' ');
            cmdLine.Append(QuoteArg(args[i]));
        }

        STARTUPINFO si = new STARTUPINFO();
        si.cb = Marshal.SizeOf(typeof(STARTUPINFO));
        PROCESS_INFORMATION pi;

        string workDir = Path.GetDirectoryName(exePath);
        uint flags = CREATE_SUSPENDED | CREATE_NEW_PROCESS_GROUP | CREATE_BREAKAWAY_FROM_JOB;
        if (!CreateProcessW(exePath, cmdLine, IntPtr.Zero, IntPtr.Zero, false, flags, IntPtr.Zero, workDir, ref si, out pi))
        {
            flags = CREATE_SUSPENDED | CREATE_NEW_PROCESS_GROUP;
            if (!CreateProcessW(exePath, cmdLine, IntPtr.Zero, IntPtr.Zero, false, flags, IntPtr.Zero, workDir, ref si, out pi))
            {
                Console.Error.WriteLine("CreateProcessW failed: " + Marshal.GetLastWin32Error());
                return 5;
            }
        }

        try
        {
            string err;
            bool ok = InjectHandle(pi.hProcess, dllPath, out err);
            ResumeThread(pi.hThread);
            if (!ok)
            {
                Console.Error.WriteLine("Inject failed (process resumed anyway): " + err);
                return 6;
            }
            Console.WriteLine("LAUNCHED pid=" + pi.dwProcessId);
            return 0;
        }
        finally
        {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    }

    private static int RunAttach(string[] args)
    {
        if (args.Length < 3)
        {
            Console.Error.WriteLine("Usage: injector.exe --attach <pid> <dllPath>");
            return 2;
        }

        uint pid;
        if (!uint.TryParse(args[1], out pid) || pid == 0)
        {
            Console.Error.WriteLine("Invalid PID: " + args[1]);
            return 2;
        }

        string dllPath = Path.GetFullPath(args[2]);
        if (!File.Exists(dllPath))
        {
            Console.Error.WriteLine("DLL not found: " + dllPath);
            return 4;
        }

        string dllName = Path.GetFileName(dllPath);
        if (IsDllLoaded(pid, dllName))
        {
            Console.WriteLine("ALREADY pid=" + pid);
            return 0;
        }

        IntPtr hProcess = OpenProcess(
            PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ,
            false,
            pid);
        if (hProcess == IntPtr.Zero)
        {
            Console.Error.WriteLine("OpenProcess failed: " + Marshal.GetLastWin32Error());
            return 5;
        }

        try
        {
            string err;
            if (!InjectHandle(hProcess, dllPath, out err))
            {
                Console.Error.WriteLine("Inject failed: " + err);
                return 6;
            }
            Console.WriteLine("INJECTED pid=" + pid);
            return 0;
        }
        finally
        {
            CloseHandle(hProcess);
        }
    }

    private static int RunStatus(string[] args)
    {
        if (args.Length < 2)
        {
            Console.Error.WriteLine("Usage: injector.exe --status <pid> [dllName]");
            return 2;
        }
        uint pid;
        if (!uint.TryParse(args[1], out pid) || pid == 0) return 2;
        string dllName = args.Length >= 3 ? args[2] : "jumpdesktop_zh.dll";
        if (IsDllLoaded(pid, dllName))
        {
            Console.WriteLine("LOADED");
            return 0;
        }
        Console.WriteLine("NOT_LOADED");
        return 1;
    }

    private static int Main(string[] args)
    {
        if (args.Length == 0)
        {
            Console.WriteLine("Jump Desktop CN Injector");
            Console.WriteLine("  --launch <JumpClient.exe> <jumpdesktop_zh.dll> [args...]");
            Console.WriteLine("  --attach <pid> <jumpdesktop_zh.dll>");
            Console.WriteLine("  --status <pid> [dllName]");
            return 1;
        }

        switch (args[0].ToLowerInvariant())
        {
            case "--launch": return RunLaunch(args);
            case "--attach": return RunAttach(args);
            case "--status": return RunStatus(args);
            default:
                Console.Error.WriteLine("Unknown command: " + args[0]);
                return 2;
        }
    }
}
