#Requires -Version 5.1
<#
新建任务时返回绝对路径。默认只列出路径和创建时间与标记匹配的任务。标记用于防误操作。
.\00_env\work.ps1 -New bow
.\00_env\work.ps1 -Run $path
.\00_env\work.ps1 -Run $path -Recycle
#>
[CmdletBinding(DefaultParameterSetName='List', SupportsShouldProcess)]
param(
    [Parameter(Mandatory,ParameterSetName='New')]
    [ValidatePattern('^[A-Za-z][A-Za-z0-9_-]{0,39}$')][string]$New,
    [Parameter(Mandatory,ParameterSetName='Run')][string]$Run,
    [Parameter(ParameterSetName='Run')][switch]$Recycle
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$tasks = Join-Path $root '02_build\latest\runs'
$marker = '.mhgu-task'
$pattern = '^[A-Za-z][A-Za-z0-9_-]{0,39}-\d{8}-\d{6}-[a-f0-9]{12}$'

function Assert-PlainItem([string]$Name) {
    $item = Get-Item -LiteralPath $Name -Force
    if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "拒绝处理联接或符号链接 $Name" }
    if ($item.FullName -cne $Name) { throw "路径不一致 $Name" }
}
# Check each component before entering it, including the workspace root.
$path = [IO.Path]::GetPathRoot($tasks)
foreach ($name in $tasks.Substring($path.Length).Split('\')) {
    $path = Join-Path $path $name
    if (!(Test-Path -LiteralPath $path)) {
        if ($PSCmdlet.ParameterSetName -eq 'List') { return }
        if (!$New -or !$path.StartsWith($root+'\02_build\latest')) { throw "找不到 $path" }
        if ($WhatIfPreference) { return }
        New-Item -Path $path -ItemType Directory -ErrorAction Stop | Out-Null
    }
    Assert-PlainItem $path
}
function Get-RunStamp([string]$Directory) {
    $created = [IO.Directory]::GetCreationTimeUtc($Directory).ToFileTimeUtc()
    return "mhgu-run-v1`n$Directory`n$created"
}
if ($New) {
    $leaf = '{0}-{1}-{2}' -f $New,(Get-Date -Format 'yyyyMMdd-HHmmss'),[guid]::NewGuid().ToString('N').Substring(0,12)
    $newPath = Join-Path $tasks $leaf
    if ($PSCmdlet.ShouldProcess($newPath, '创建任务目录')) {
        New-Item -Path $newPath -ItemType Directory -ErrorAction Stop | Out-Null
        Assert-PlainItem $newPath
        [IO.File]::WriteAllText((Join-Path $newPath $marker), (Get-RunStamp $newPath))
        $newPath
    }
    return
}

function Get-RunSummary([string]$Directory) {
    $leaf = Split-Path -Path $Directory -Leaf
    if ($leaf -cnotmatch $pattern -or (Join-Path $tasks $leaf) -cne $Directory) {
        throw "只接受 runs 下的完整任务路径 $Directory"
    }
    Assert-PlainItem $Directory
    if ((Resolve-Path -LiteralPath $Directory).ProviderPath -cne $Directory) { throw '任务路径无法核对' }
    $stamp = Join-Path $Directory $marker
    Assert-PlainItem $stamp
    if ((Get-Item -LiteralPath $stamp -Force).Length -gt 4096) { throw '任务标记过大' }
    if ([IO.File]::ReadAllText($stamp) -cne (Get-RunStamp $Directory)) { throw '任务标记不符' }
    $pending = [Collections.Generic.Stack[string]]::new()
    $pending.Push($Directory)
    [long]$size=0
    $count=0
    while ($pending.Count) {
        $folder = [IO.DirectoryInfo]::new($pending.Pop())
        foreach ($item in $folder.EnumerateFileSystemInfos()) {
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "目录内含联接 $($item.FullName)" }
            if ($item.Name -in '.git','.keep') { throw "存在仓库或保留标记 $($item.FullName)" }
            if ($item.Attributes -band [IO.FileAttributes]::Directory) { $pending.Push($item.FullName) }
            elseif ($item.FullName -ne $stamp) { $size += $item.Length; $count++ }
        }
    }
    [pscustomobject]@{ Files=$count; MiB=[math]::Round($size/1MB,2); Path=$Directory }
}
if ($Run) {
    $info = Get-RunSummary $Run
    if (!$Recycle) { $info; return }
    if ($PSCmdlet.ShouldProcess($info.Path, "回收任务目录，含 $($info.Files) 个文件")) {
        Add-Type -AssemblyName Microsoft.VisualBasic
        $null = Get-RunSummary $Run
        [Microsoft.VisualBasic.FileIO.FileSystem]::DeleteDirectory($Run, 'OnlyErrorDialogs', 'SendToRecycleBin')
        if (Test-Path -LiteralPath $Run) { throw "回收失败，已保留 $Run" }
        Write-Output "已移至回收站 $Run"
    }
} else {
    Get-ChildItem -LiteralPath $tasks -Directory -Force | ForEach-Object {
        try { Get-RunSummary $_.FullName } catch { Write-Warning $_.Exception.Message }
    }
}
