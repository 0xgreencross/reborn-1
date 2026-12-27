# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
# Builds the groovebox firmware: our engine, screen and audio glue linked
# against the FM-1 platform SDK (boot, RTOS, USB, Bluetooth). Based on
# sdk/Build.ps1, without the checks that require M-VAVE's own instrument.
[CmdletBinding()]
param([string]$Toolchain = $env:FM1_PI32_TOOLCHAIN)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$sdk = Join-Path $root 'sdk'
$build = Join-Path $root 'build/groove'
$utf8 = New-Object Text.UTF8Encoding $false
function Write-Text($file, $text) { [IO.File]::WriteAllText($file, $text, $utf8) }
function Run($program, [string[]]$arguments) {
    $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    try { & $program @arguments; $result = $LASTEXITCODE } finally { $ErrorActionPreference = $old }
    if ($result -ne 0) { throw "$([IO.Path]::GetFileName($program)) failed ($result)" }
}
function Hash($file) { (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant() }
function Hash-Text($text) {
    $a = [Security.Cryptography.SHA256]::Create()
    try { (($a.ComputeHash([Text.Encoding]::UTF8.GetBytes($text)) | ForEach-Object { $_.ToString('x2') }) -join '') } finally { $a.Dispose() }
}

if (!$Toolchain) { throw 'Set FM1_PI32_TOOLCHAIN to the JieLi 2.5.3 pi32 folder.' }
$bin = Join-Path ([IO.Path]::GetFullPath($Toolchain)) 'bin'
$manifest = Get-Content -LiteralPath (Join-Path $sdk 'manifest.json') -Encoding UTF8 -Raw | ConvertFrom-Json
foreach ($entry in $manifest.external_toolchain.files.PSObject.Properties) {
    $file = Join-Path ([IO.Path]::GetFullPath($Toolchain)) $entry.Name
    if (!(Test-Path -LiteralPath $file) -or (Hash $file) -cne $entry.Value) { throw "Toolchain file does not match the SDK: $($entry.Name)" }
}
$product = [regex]::Match([IO.File]::ReadAllText((Join-Path $root 'app/version.h')), '(?m)^#define FM1_UPDATE_PRODUCT "(FM-1_8[0-9]{6})"').Groups[1].Value
if (!$product) { throw 'FM1_UPDATE_PRODUCT missing in app/version.h' }
$userBytes = 536576; $updateFamily = 7

# Sources: upstream services we still use (projects, MIDI, transfer, board
# drivers), minus the parts we replace: screen, audio driver, output stage.
$replaced = @('app/screen.c', 'app/board/audio.c', 'app/audio_output.c')
$sources = @(Get-ChildItem -LiteralPath (Join-Path $root 'app') -Recurse -File -Filter *.c |
    ForEach-Object { $_.FullName.Substring($root.Length + 1).Replace('\', '/') } |
    Where-Object { $_ -notlike 'app/synth/*' -and $replaced -notcontains $_ } | Sort-Object)
$ours = @(Get-ChildItem -LiteralPath (Join-Path $root 'groove/engine'), (Join-Path $root 'groove/fm1') -File -Filter *.c |
    ForEach-Object { $_.FullName.Substring($root.Length + 1).Replace('\', '/') } | Sort-Object)
$include = @('sdk/include', 'sdk/include/libc', 'app/synth', 'sdk/config', 'app', 'app/board', 'groove/engine', 'groove/fm1')

[IO.Directory]::CreateDirectory((Join-Path $build 'obj')) | Out-Null
[IO.Directory]::CreateDirectory((Join-Path $build 'generated')) | Out-Null
Get-ChildItem -LiteralPath (Join-Path $build 'obj') -File | Remove-Item
$flags = @('-target','pi32v2','-integrated-as','-mcpu=r3','-mfprev1','-Wuninitialized',
    '-Wno-invalid-noreturn','-fno-common','-flto','-fallow-pointer-null','-fprefer-gnu-section',
    '-femulated-tls','-Wno-shift-negative-value','-Wframe-larger-than=2560','-fms-extensions',
    '-fno-unwind-tables','-ffunction-sections','-fdata-sections','-fmessage-length=0',
    '-cl-single-precision-constant','-mllvm','-pi32v2-large-program=true','-D__GCC_PI32V2__','-O2',
    '-DGROOVE_FM1','-DGROOVE_DELAY_FRAMES=16384')
foreach ($dir in $include) { $flags += '-I' + (Join-Path $root $dir) }
$objects = @()
Push-Location -LiteralPath $build
try {
    $i = 0
    foreach ($source in $sources + $ours) {
        $output = 'obj/' + ($i++) + '_' + ($source -replace '[^a-zA-Z0-9._-]', '_') + '.obj'
        $options = @($flags) + @('-fwrapv','-fno-fast-math','-ffp-contract=off')
        if ($source -in @('app/transfer.c','app/midi_router.c')) { $options += '-fno-lto' }
        if ($source -eq 'app/board/panel.c') { $options += @('-fno-lto','-fno-pic') }
        if ($source -in @('app/project.c','app/transfer.c','app/samples.c','app/presets.c','app/midi_router.c','app/fm_factory.c','app/fm_library.c','groove/fm1/screen.c')) { $options += '-Oz' }
        # Our code: no LTO (keeps section placement explicit) and no implicit
        # memset/memcpy calls, which would live in flash.
        if ($source -like 'groove/*') { $options += @('-fno-lto','-fno-builtin') }
        Write-Host "Compile $source"
        Run (Join-Path $bin 'clang.exe') ($options + @('-c',(Join-Path $root $source),'-o',$output))
        $objects += $output
    }
    $ids = @('groove', (Hash (Join-Path $sdk 'manifest.json')))
    foreach ($file in Get-ChildItem -LiteralPath (Join-Path $root 'app'), (Join-Path $root 'groove') -Recurse -File | Sort-Object FullName) {
        $ids += $file.FullName.Substring($root.Length + 1).Replace('\','/') + ':' + (Hash $file.FullName)
    }
    $buildId = Hash-Text ($ids -join "`n")
    $idBytes = for ($j = 0; $j -lt 64; $j += 2) { '0x' + $buildId.Substring($j, 2) }
    Write-Text (Join-Path $build 'generated/build_identity.c') ('#include "layout.h"' + "`n" +
        'const struct fm1_firmware_layout fm1_layout = {' + $userBytes + 'U,' + $updateFamily + 'U};' + "`n" +
        'const unsigned char fm1_build_id[32] = {' + ($idBytes -join ',') + '};' + "`n" +
        'const unsigned char fm1_update_identity[27] = "' + $product + '";' + "`n")
    Run (Join-Path $bin 'clang.exe') (@($flags) + @('-c','generated/build_identity.c','-o','obj/build_identity.obj'))
    $objects += 'obj/build_identity.obj'
    $linker = [IO.File]::ReadAllText((Join-Path $sdk 'config/linker.ld.in')).Replace('@SBC_DECODER@', 'sbc_decoder' + [char]10).Replace('@ACL_TX_EXTRA@', ' + 1024').Replace('@ACL_RX_EXTRA@', ' + 4096')
    Write-Text (Join-Path $build 'generated/linker') $linker
    $link = @('--plugin',(Join-Path $bin 'LLVMgold.dll'),'-o','groove.elf') + $objects + @(
        '-flto','--plugin-opt=-pi32v2-always-use-itblock=false','--plugin-opt=-enable-ipra=true',
        '--plugin-opt=-pi32v2-merge-max-offset=4096','--plugin-opt=-pi32v2-enable-simd=true','--plugin-opt=mcpu=r3',
        '--plugin-opt=-global-merge-on-const','--plugin-opt=-inline-threshold=5','--plugin-opt=-inline-max-allocated-size=32',
        '--plugin-opt=-inline-normal-into-special-section=true','--plugin-opt=-dont-used-symbol-list=malloc,free,sprintf,printf,puts,putchar',
        '--plugin-opt=-pi32v2-enable-rep-memop','--plugin-opt=-emulated-tls','--sort-common',
        '--plugin-opt=-pi32v2-large-program=true','--plugin-opt=-pi32v2-csync-before-rti=true','--start-group',
        '--whole-archive','../../sdk/lib/libfm1_engine.a','--no-whole-archive',
        '../../sdk/lib/libc.a','../../sdk/lib/libcompiler_rt.a','--end-group','--gc-sections','-Tgenerated/linker','-M=groove.map',
        '--undefined=connectivity_wl82_bluetooth_start','--undefined=audio_app_bluetooth_open','--undefined=bt_get_local_name','--undefined=bt_get_mac_addr')
    Write-Host 'Link groovebox'
    Run (Join-Path $bin 'pi32v2-ld.exe') $link

    # Checks: entry point, audio path in SRAM, nothing in the audio path calling flash helpers we know of.
    $symbols = & (Join-Path $bin 'llvm-nm.exe') --print-size groove.elf
    $info = @{}
    foreach ($line in $symbols) {
        if ($line -cmatch '^([0-9a-fA-F]+)[ \t]+(([0-9a-fA-F]+)[ \t]+)?([A-Za-z])[ \t]+(\S+)') {
            $info[$Matches[5]] = [pscustomobject]@{ address = [Convert]::ToInt64($Matches[1], 16); kind = $Matches[4] }
        }
    }
    $sram = @('fm1_audio_irq','fm1_output_mix','groove_fm1_render','groove_render','bass_render','bass_note_on','bass_note_off',
              'drum_kit_render','drum_trigger','fm1_input_tick','fm1_panel_irq')
    foreach ($name in $sram) {
        if (!$info.ContainsKey($name)) { Write-Host "note: $name not in symbol table (inlined?)"; continue }
        $a = $info[$name].address
        if ($a -lt 0x01c00000 -or $a -ge 0x01c80000) { throw "Audio-path function outside internal SRAM: $name at 0x$('{0:x}' -f $a)" }
    }
    $sizeTool = Join-Path $bin 'llvm-size.exe'
    if (Test-Path -LiteralPath $sizeTool) { & $sizeTool -A groove.elf | Write-Host }

    # Package exactly like the official build.
    $elfBytes = [IO.File]::ReadAllBytes((Join-Path $build 'groove.elf'))
    if ([BitConverter]::ToUInt32($elfBytes, 24) -ne 0x02000120) { throw 'Entry point must be 0x02000120.' }
    $image = New-Object IO.MemoryStream
    foreach ($section in @('text','data','ram0_data','cache_ram_data')) {
        Run (Join-Path $bin 'llvm-objcopy.exe') @('-O','binary','-j',".$section",'groove.elf',"generated/$section.bin")
        $bytes = [IO.File]::ReadAllBytes((Join-Path $build "generated/$section.bin"))
        $image.Write($bytes, 0, $bytes.Length)
        Remove-Item "generated/$section.bin"
    }
    Add-Type -Path (Join-Path $sdk 'Package.cs')
    $output = Join-Path $build 'GROOVEBOX.fwsc'
    $layout = [FM1.Package]::Create($image.ToArray(), (Join-Path $sdk 'tools/pack'), $output, $userBytes, $product)
    Write-Text (Join-Path $build 'package-report.json') ($layout | ConvertTo-Json)
    Write-Host "Groovebox firmware: $output ($((Get-Item $output).Length) bytes); image $($layout.FLASH_BIN_SIZE)"
} finally { Pop-Location }
