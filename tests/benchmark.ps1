param([ValidateRange(2,3600)][int]$Seconds=15)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (!('PruneBenchWindow' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public class PruneBenchWindow {
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string cls,string title);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr w,out int owner);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr w,uint msg,IntPtr wp, IntPtr lp);
    public static IntPtr Find(int pid) {
        int owner;
        var w=FindWindow("Prune.Pet.1","Prune [test]");
        GetWindowThreadProcessId(w,out owner);
        return owner==pid ? w : IntPtr.Zero;
    }
}
'@
}
$pet = Start-Process -FilePath (Join-Path $root 'dist\Prune.exe') -ArgumentList '--verify' -PassThru
try {
    $end = [DateTime]::Now.AddSeconds(15)
    do {
        Start-Sleep -Milliseconds 150
        $pet.Refresh()
        if ($pet.HasExited) {throw 'Test instance closed. Check for an existing --verify window.'}
    } until ([PruneBenchWindow]::Find($pet.Id) -ne [IntPtr]::Zero -or [DateTime]::Now -gt $end)
    if ([PruneBenchWindow]::Find($pet.Id) -eq [IntPtr]::Zero) {throw 'No test window.'}
    Start-Sleep -Milliseconds 450
    & (Join-Path $PSScriptRoot 'measure.ps1') -PetId $pet.Id -Seconds $Seconds -OutFile (Join-Path $root 'verification\perf.json')
} finally {
    if (!$pet.HasExited) {
        $w=[PruneBenchWindow]::Find($pet.Id)
        if ($w -ne [IntPtr]::Zero) {[void][PruneBenchWindow]::PostMessage($w,16,[IntPtr]::Zero,[IntPtr]::Zero)}
        if (!$pet.WaitForExit(4000)) {throw 'Test window did not close.'}
    }
    $pet.Dispose()
}
