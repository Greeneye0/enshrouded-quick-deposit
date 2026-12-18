param([string]$Kiln="C:\Program Files (x86)\Steam\steamapps\common\Enshrouded\kiln")
$ErrorActionPreference='Stop'
$runtime=(Get-ChildItem "$Kiln/dotnet/shared/Microsoft.NETCore.App/10.*" -Directory | Sort-Object {[version]$_.Name} | Select-Object -Last 1).FullName
$compiler=(Get-ChildItem "$env:ProgramFiles/dotnet/sdk/*/Roslyn/bincore/csc.dll" | Sort-Object FullName | Select-Object -Last 1).FullName
$refs=foreach($name in 'System.Private.CoreLib','System.Runtime','System.Collections','System.IO.MemoryMappedFiles','System.Runtime.InteropServices','System.ComponentModel.Primitives','System.Console'){"/r:$runtime/$name.dll"}
$refs+=foreach($name in 'Api','Client','Ui'){"/r:$Kiln/host/Kiln.$name.dll"}
$manifest=Get-Content "$PSScriptRoot/kiln.mod.json" -Raw | ConvertFrom-Json
$out=(New-Item -ItemType Directory -Force "$PSScriptRoot/../build/kiln-controls").FullName
dotnet $compiler /nologo /nostdlib /target:library /nullable:enable /optimize /deterministic @refs "/out:$out/$($manifest.entryAssembly)" "$PSScriptRoot/Companion.cs"
if($LASTEXITCODE){throw "Kiln companion failed to compile"}
Copy-Item "$PSScriptRoot/kiln.mod.json","$PSScriptRoot/mod-icon.png" -Destination $out
Copy-Item "$PSScriptRoot/previews" -Destination $out -Recurse -Force
