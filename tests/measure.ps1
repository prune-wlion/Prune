# Windows PowerShell 5.1. Pass the PID of the instrumented Prune window.
# Samples the pet process only. Desktop compositor and helper costs are excluded.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateRange(1,2147483647)][int]$PetId,
    [ValidateRange(2,3600)][int]$Seconds = 10,
    [string]$OutFile = (Join-Path $PSScriptRoot '..\verification\perf.json')
)
$ErrorActionPreference = 'Stop'

if (-not ('PruneMeter' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

public sealed class PruneMeter : IDisposable
{
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    static extern IntPtr FindWindowEx(IntPtr parent, IntPtr after, string cls, string title);
    [DllImport("user32.dll")]
    static extern uint GetWindowThreadProcessId(IntPtr hwnd, out int pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern IntPtr SendMessageTimeout(IntPtr hwnd, uint msg, IntPtr cmd, IntPtr arg,
                                           uint flags, uint ms, out IntPtr result);

    readonly int pid;
    readonly IntPtr window;
    public PruneMeter(int processId)
    {
        pid = processId;
        int owner;
        while ((window = FindWindowEx(IntPtr.Zero, window, "Prune.Pet.1", "Prune [test]")) != IntPtr.Zero)
            if (GetWindowThreadProcessId(window, out owner) != 0 && owner == pid) return;
        throw new InvalidOperationException("No Prune.Pet.1 window for PID " + pid);
    }
    public long Send(int command)
    {
        int owner;
        IntPtr result;
        if (GetWindowThreadProcessId(window, out owner) == 0 || owner != pid ||
            SendMessageTimeout(window, 0x8051, (IntPtr)command, IntPtr.Zero,
                               0x22, 2000, out result) == IntPtr.Zero)
            throw new InvalidOperationException("Prune exited or did not answer the benchmark message");
        return result.ToInt64();
    }

    // Keep one query open. Each formatted percentage is the change since
    // the previous collection, including collections with zero GPU activity.
    [StructLayout(LayoutKind.Sequential)] struct Value { public uint Status; public double Percent; }
    [StructLayout(LayoutKind.Sequential)] struct Item { public IntPtr Name; public Value Counter; }
    [DllImport("pdh.dll", CharSet = CharSet.Unicode)]
    static extern uint PdhOpenQuery(string source, IntPtr data, out IntPtr query);
    [DllImport("pdh.dll", CharSet = CharSet.Unicode)]
    static extern uint PdhAddEnglishCounter(IntPtr q, string name, IntPtr data, out IntPtr counter);
    [DllImport("pdh.dll")] static extern uint PdhCollectQueryData(IntPtr q);
    [DllImport("pdh.dll", CharSet = CharSet.Unicode)]
    static extern uint PdhGetFormattedCounterArray(IntPtr counter, uint format,
                                                  ref uint bytes, out uint count, IntPtr buffer);
    [DllImport("pdh.dll")] static extern uint PdhCloseQuery(IntPtr q);
    static void Check(uint status)
    {
        if (status != 0) throw new InvalidOperationException("PDH 0x" + status.ToString("X8"));
    }
    IntPtr query, counter;
    public void PrimeGpu()
    {
        Dispose();
        Check(PdhOpenQuery(null, IntPtr.Zero, out query));
        Check(PdhAddEnglishCounter(query, @"\GPU Engine(*)\Utilization Percentage",
                                   IntPtr.Zero, out counter));
        Check(PdhCollectQueryData(query));
    }
    public Dictionary<string, double> GpuSample()
    {
        Check(PdhCollectQueryData(query));
        const uint FmtDouble = 0x200, MoreData = 0x800007D2;
        string prefix = "pid_" + pid + "_";
        var samples = new Dictionary<string, double>();
        uint bytes = 0, count;
        uint status = PdhGetFormattedCounterArray(counter, FmtDouble, ref bytes, out count, IntPtr.Zero);
        if (status != MoreData) Check(status);
        int stride = Marshal.SizeOf(typeof(Item));
        IntPtr buffer = Marshal.AllocHGlobal(checked((int)bytes));
        try
        {
            Check(PdhGetFormattedCounterArray(counter, FmtDouble, ref bytes, out count, buffer));
            for (int i = 0; i < count; ++i) {
                IntPtr address = IntPtr.Add(buffer, i * stride);
                string instance = Marshal.PtrToStringUni(Marshal.ReadIntPtr(address));
                if (!instance.StartsWith(prefix, StringComparison.OrdinalIgnoreCase)) continue;
                var value = ((Item)Marshal.PtrToStructure(address, typeof(Item))).Counter;
                if (value.Status <= 1 && value.Percent >= 0 && value.Percent <= 100)
                    samples[instance.Substring(prefix.Length)] = value.Percent;
            }
        }
        finally { Marshal.FreeHGlobal(buffer); }
        return samples;
    }
    public void Dispose()
    {
        if (query != IntPtr.Zero) PdhCloseQuery(query);
        query = counter = IntPtr.Zero;
    }
}
'@
}

function Measure-PrunePhase([int]$Mode, [string]$Name) {
    [void]$meter.Send($Mode)
    Start-Sleep -Milliseconds 2500
    $issue = $null
    try { $meter.PrimeGpu() } catch { $issue = $_.Exception.GetBaseException().Message }
    $samples = @()
    $engines = @{}
    $gpuElapsed = 0.0
    $ws = $private = 0.0
    $startFrames = $meter.Send(0)
    $pet.Refresh()
    $startCpu = $pet.TotalProcessorTime.TotalSeconds
    $clock = [Diagnostics.Stopwatch]::StartNew()
    for ($index = 1; $index -le $Seconds; $index++) {
        $delay = 1000 * $index - $clock.ElapsedMilliseconds
        if ($delay -gt 0) { Start-Sleep -Milliseconds $delay }
        $pet.Refresh()
        if ($Mode -eq 3 -and $meter.Send(5) -ne 7) {
            throw 'Sleep interrupted during measurement. Run again with the test window undisturbed.'
        }
        $ws += $pet.WorkingSet64
        $private += $pet.PrivateMemorySize64
        if ($index -eq $Seconds) {
            $frames = $meter.Send(0) - $startFrames
            $cpu = $pet.TotalProcessorTime.TotalSeconds - $startCpu
            $elapsed = $clock.Elapsed.TotalSeconds
        }
        if ($issue) { continue }
        try {
            $values = $meter.GpuSample()
            $end = $clock.Elapsed.TotalSeconds
            $span = $end - $gpuElapsed
            $gpuElapsed = $end
            if ($values.Count -eq 0) { continue }
            $max = 0.0
            foreach ($entry in $values.GetEnumerator()) {
                $max = [Math]::Max($max, $entry.Value)
                $engines[$entry.Key] += $entry.Value * $span
            }
            $samples += [PSCustomObject]@{ Span = $span; MaxPercent = $max }
        } catch { $issue = $_.Exception.GetBaseException().Message }
    }
    if (($frames -le 0 -and $Mode -ne 3) -or $frames -lt 0) {
        throw "No valid frame counter in phase $Name. Check the benchmark launch option."
    }
    $mean = $peak = $null
    $means = [ordered]@{}
    if ($samples.Count -eq 0) {
        if (-not $issue) { $issue = 'No valid GPU Engine samples for this PID' }
    } else {
        $total = $sum = $peak = 0.0
        foreach ($sample in $samples) {
            $sum += $sample.MaxPercent * $sample.Span
            $total += $sample.Span
            $peak = [Math]::Max($peak, $sample.MaxPercent)
        }
        $mean = [Math]::Round($sum / $total, 5)
        $peak = [Math]::Round($peak, 5)
        foreach ($key in ($engines.Keys | Sort-Object)) {
            if ($engines[$key] -gt 0) { $means[$key] = [Math]::Round($engines[$key] / $total, 5) }
        }
        if (-not $issue -and $samples.Count -ne $Seconds) { $issue = 'Partial GPU sample coverage' }
    }
    [ordered]@{
        phase = $Name
        elapsedSeconds = [Math]::Round($elapsed, 5)
        frames = $frames
        fps = [Math]::Round($frames / $elapsed, 3)
        cpuSeconds = $cpu
        cpuOneCorePercent = [Math]::Round(100 * $cpu / $elapsed, 5)
        cpuMachinePercent = [Math]::Round(100 * $cpu / $elapsed / [Environment]::ProcessorCount, 5)
        workingSetMeanMiB = [Math]::Round($ws / $Seconds / 1MB, 2)
        privateBytesMeanMiB = [Math]::Round($private / $Seconds / 1MB, 2)
        gpuSamples = $samples.Count
        gpuMeanPercent = $mean
        gpuPeakPercent = $peak
        gpuNonzeroEngineMeansPercent = $means
        gpuIssue = $issue
    }
}

$pet = Get-Process -Id $PetId
$meter = [PruneMeter]::new($PetId)
try {
    if ($meter.Send(23) -ne 1) { throw 'Expected a Prune --verify window.' }
    Start-Sleep -Milliseconds 1300
    $report = [ordered]@{
        started = [DateTimeOffset]::Now.ToString('o')
        pid = $PetId
        logicalProcessors = [Environment]::ProcessorCount
        sizeDIP = $meter.Send(12)
        heightPixels = $meter.Send(7)
        gravity = [bool]$meter.Send(19)
        orb = [bool]$meter.Send(20)
        companion = [bool]$meter.Send(25)
        softwareRendering = [bool]$meter.Send(17)
        settleSeconds = 2.5
        requestedSecondsPerPhase = $Seconds
        gpuMethod = 'PDH GPU Engine, mean of per-interval busiest engine for PID, weighted by duration'
        frameMethod = 'Successful window presents reported by Prune divided by elapsed wall time'
        phases = @(
            Measure-PrunePhase 1 idle
            Measure-PrunePhase 2 interaction
            Measure-PrunePhase 3 sleep
        )
    }
} finally {
    $meter.Dispose()
    if (-not $pet.HasExited) { [void]$meter.Send(4) }
    $pet.Dispose()
}
$json = $report | ConvertTo-Json -Depth 6
$json | Set-Content -LiteralPath $OutFile -Encoding UTF8
$json
