param(
    [Parameter(Mandatory)][string]$Executable,
    [Parameter(Mandatory)][string]$Evidence
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing, System.Windows.Forms, UIAutomationClient, UIAutomationTypes
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Drawing;
using System.Runtime.InteropServices;

public static class ErgasisIconCheck
{
    [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
    private static extern uint ExtractIconEx(string path, int index, [Out] IntPtr[] large, [Out] IntPtr[] small, uint count);
    [DllImport("user32.dll")]
    private static extern bool DestroyIcon(IntPtr icon);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr FindWindow(string className, string windowName);
    [DllImport("user32.dll")]
    private static extern IntPtr SendMessageTimeout(IntPtr hwnd, uint message, IntPtr wParam,
        IntPtr lParam, uint flags, uint timeout, out IntPtr result);

    public static Bitmap FileIcon(string path, bool small)
    {
        var icons = new IntPtr[1];
        ExtractIconEx(path, 0, small ? null : icons, small ? icons : null, 1);
        if (icons[0] == IntPtr.Zero)
            throw new InvalidOperationException("The executable has no embedded icon");
        try { using (var icon = Icon.FromHandle(icons[0])) { return icon.ToBitmap(); } }
        finally { DestroyIcon(icons[0]); }
    }

    public static Bitmap WindowIcon(IntPtr hwnd)
    {
        foreach (var size in new[] { 0, 1, 2 })
        {
            IntPtr result;
            if (SendMessageTimeout(hwnd, 0x007f, new IntPtr(size), IntPtr.Zero, 2, 1000, out result) != IntPtr.Zero
                    && result != IntPtr.Zero)
            {
                using (var icon = Icon.FromHandle(result)) { return icon.ToBitmap(); }
            }
        }
        throw new InvalidOperationException("The live window did not expose WM_GETICON");
    }
}
'@

function Save-CheckedIcon($bitmap, [string]$name) {
    try {
        $teal = $false
        $ivory = $false
        for ($y = 0; $y -lt $bitmap.Height; $y++) {
            for ($x = 0; $x -lt $bitmap.Width; $x++) {
                $pixel = $bitmap.GetPixel($x, $y)
                if ($pixel.A -lt 160) { continue }
                if ($pixel.R -lt 125 -and $pixel.G -gt 155 -and $pixel.B -gt 120) { $teal = $true }
                if ($pixel.R -gt 210 -and $pixel.G -gt 195 -and $pixel.B -gt 170) { $ivory = $true }
            }
        }
        $bitmap.Save((Join-Path $Evidence "$name.png"), [Drawing.Imaging.ImageFormat]::Png)
        if (!$teal -or !$ivory) { throw "$name does not contain the orbital helmet palette" }
        Write-Host "PASS $name $($bitmap.Width)x$($bitmap.Height)"
    } finally { $bitmap.Dispose() }
}

function Save-ShellCapture($element, [string]$name) {
    if ($null -eq $element -or $element.Current.IsOffscreen) { return $false }
    $bounds = $element.Current.BoundingRectangle
    $rect = [Drawing.Rectangle]::new([int]$bounds.X, [int]$bounds.Y, [int]$bounds.Width, [int]$bounds.Height)
    $rect = [Drawing.Rectangle]::Intersect($rect, [Windows.Forms.SystemInformation]::VirtualScreen)
    if ($rect.Width -le 0 -or $rect.Height -le 0) { return $false }
    $bitmap = [Drawing.Bitmap]::new($rect.Width, $rect.Height)
    $graphics = [Drawing.Graphics]::FromImage($bitmap)
    try {
        $graphics.CopyFromScreen($rect.Location, [Drawing.Point]::Empty, $rect.Size)
        $bitmap.Save((Join-Path $Evidence "$name.png"), [Drawing.Imaging.ImageFormat]::Png)
        return $true
    } finally {
        $graphics.Dispose()
        $bitmap.Dispose()
    }
}

function Find-NamedElement($root, [string[]]$names) {
    if ($null -eq $root) { return $null }
    foreach ($name in $names) {
        if (!$name) { continue }
        $property = [System.Windows.Automation.AutomationElement]::NameProperty
        $condition = [System.Windows.Automation.PropertyCondition]::new($property, $name)
        $item = $root.FindFirst([System.Windows.Automation.TreeScope]::Descendants, $condition)
        if ($null -ne $item) { return $item }
    }
    return $null
}

$Executable = (Resolve-Path $Executable).Path
$Evidence = (New-Item $Evidence -ItemType Directory -Force).FullName
Save-CheckedIcon ([ErgasisIconCheck]::FileIcon($Executable, $true)) 'explorer-small-icon'
Save-CheckedIcon ([ErgasisIconCheck]::FileIcon($Executable, $false)) 'explorer-large-icon'

$job = Start-Process -FilePath $Executable -PassThru
try {
    $deadline = [DateTime]::UtcNow.AddSeconds(25)
    do {
        Start-Sleep -Milliseconds 300
        $job.Refresh()
        if ($job.HasExited) { throw "Packaged Ergasis exited with code $($job.ExitCode)" }
        $window = $job.MainWindowHandle
    } while ($window -eq [IntPtr]::Zero -and [DateTime]::UtcNow -lt $deadline)
    if ($window -eq [IntPtr]::Zero) { throw 'The packaged Ergasis window did not start' }
    Save-CheckedIcon ([ErgasisIconCheck]::WindowIcon($window)) 'taskbar-window-icon'

    $result = @{ explorerScreenshot = $false; taskbarScreenshot = $false; interactiveSession = [Environment]::UserInteractive }
    try {
        $tray = [ErgasisIconCheck]::FindWindow('Shell_TrayWnd', $null)
        if ($tray -ne [IntPtr]::Zero) {
            $trayElement = [System.Windows.Automation.AutomationElement]::FromHandle($tray)
            $button = Find-NamedElement $trayElement @($job.MainWindowTitle, "Ergasis", "$($job.MainWindowTitle) - 1 running window")
            if ($null -ne $button) { $result.taskbarScreenshot = Save-ShellCapture $button 'taskbar' }
            if (!$result.taskbarScreenshot) { [void](Save-ShellCapture $trayElement 'taskbar-full') }

            $folder = Split-Path $Executable -Parent
            $shell = New-Object -ComObject Shell.Application
            $shell.Open($folder)
            $deadline = [DateTime]::UtcNow.AddSeconds(10)
            do {
                Start-Sleep -Milliseconds 300
                $explorer = @($shell.Windows() | Where-Object { $_.Document.Folder.Self.Path -eq $folder } | Select-Object -First 1)
            } while ($explorer.Count -eq 0 -and [DateTime]::UtcNow -lt $deadline)
            if ($explorer.Count -gt 0) {
                $view = [System.Windows.Automation.AutomationElement]::FromHandle([IntPtr]$explorer[0].HWND)
                $file = Find-NamedElement $view @('ergasis.exe', 'ergasis')
                if ($null -ne $file) { $result.explorerScreenshot = Save-ShellCapture $file 'explorer' }
                if (!$result.explorerScreenshot) { [void](Save-ShellCapture $view 'explorer-full') }
                $explorer[0].Quit()
            }
        }
    } catch {
        Write-Warning "Interactive shell capture was unavailable: $_"
    }
    $result | ConvertTo-Json | Tee-Object -FilePath (Join-Path $Evidence 'shell-check.json')
} finally {
    if (!$job.HasExited) { Stop-Process -Id $job.Id }
}
