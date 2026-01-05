# PowerShell 脚本：从 imageres.dll 提取显示器图标
Add-Type -AssemblyName System.Drawing

# 提取图标的函数
Add-Type @"
using System;
using System.Runtime.InteropServices;
using System.Drawing;

public class IconExtractor {
    [DllImport("shell32.dll", CharSet = CharSet.Auto)]
    public static extern IntPtr ExtractIcon(IntPtr hInst, string lpszExeFileName, int nIconIndex);
    
    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool DestroyIcon(IntPtr hIcon);
}
"@

$dllPath = "C:\Windows\System32\imageres.dll"
$iconIndex = 140  # 显示器图标索引 (0-based, 所以141变成140)

# 提取图标
$hIcon = [IconExtractor]::ExtractIcon([IntPtr]::Zero, $dllPath, $iconIndex)

if ($hIcon -ne [IntPtr]::Zero) {
    $icon = [System.Drawing.Icon]::FromHandle($hIcon)
    
    # 保存为 ico 文件
    $scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
    $icoPath = Join-Path $scriptDir "ScreenLight.ico"
    
    $fs = [System.IO.File]::Create($icoPath)
    $icon.Save($fs)
    $fs.Close()
    
    Write-Host "图标已保存到: $icoPath"
    
    # 复制为 small.ico
    Copy-Item $icoPath (Join-Path $scriptDir "small.ico")
    Write-Host "small.ico 已创建"
    
    [IconExtractor]::DestroyIcon($hIcon)
} else {
    Write-Host "无法提取图标"
}

Write-Host "完成！请重新编译项目。"
