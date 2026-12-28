; Installateur de Nid (Inno Setup 6). Compilé par packaging\build-release.ps1.
#ifndef SourceRoot
  #define SourceRoot AddBackslash(SourcePath) + ".."
#endif
#ifndef AppVersion
  #define AppVersion "1.2.1"
#endif
#ifndef ExePath
  #define ExePath SourceRoot + "\dist\Nid.exe"
#endif
#ifndef OutputDir
  #define OutputDir SourceRoot + "\dist"
#endif

[Setup]
AppId={{C676DA4F-0FE8-413D-B342-50B3DBCA81DF}
AppName=Nid
AppVersion={#AppVersion}
AppVerName=Nid {#AppVersion}
AppPublisher=Nid contributors
AppPublisherURL=https://github.com/Masafir/Nid
AppSupportURL=https://github.com/Masafir/Nid/issues
AppUpdatesURL=https://github.com/Masafir/Nid/releases
AppCopyright=Copyright (c) 2026 Nid contributors - MIT
DefaultDirName={localappdata}\Programs\Nid
DefaultGroupName=Nid
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible and not arm64
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
OutputDir={#OutputDir}
OutputBaseFilename=Nid-{#AppVersion}-Setup
SetupIconFile={#SourceRoot}\assets\nid.ico
UninstallDisplayIcon={app}\Nid.exe
LicenseFile={#SourceRoot}\LICENSE
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
VersionInfoVersion={#AppVersion}.0
VersionInfoDescription=Nid - Installation pour le compte utilisateur
CloseApplications=yes
RestartApplications=no
SetupMutex=Local\Nid.Setup
AppMutex=Local\Nid.SingleInstance
DisableProgramGroupPage=yes
UninstallDisplayName=Nid

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[Tasks]
Name: "autostart"; Description: "Lancer Nid à l'ouverture de session (dans la zone de notification)"
Name: "desktopicon"; Description: "Créer un raccourci sur le bureau"; Flags: unchecked

[Files]
Source: "{#ExePath}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceRoot}\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceRoot}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{userprograms}\Nid"; Filename: "{app}\Nid.exe"
Name: "{userdesktop}\Nid"; Filename: "{app}\Nid.exe"; Tasks: desktopicon; Check: Fresh

[Registry]
; Date de la dernière recherche de mise à jour, écrite par l'application.
Root: HKCU; Subkey: "Software\Masafir"; Flags: dontcreatekey uninsdeletekeyifempty
Root: HKCU; Subkey: "Software\Masafir\Updates"; Flags: dontcreatekey uninsdeletekeyifempty
Root: HKCU; Subkey: "Software\Masafir\Updates\Nid"; Flags: dontcreatekey uninsdeletekey
; Même valeur que l'option « Lancer au démarrage » de Nid : les deux restent synchronisées.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "Nid"; ValueData: """{app}\Nid.exe"" --tray"; Tasks: autostart; Check: Fresh
; À la désinstallation, l'entrée est retirée même si elle a été activée depuis Nid.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: none; ValueName: "Nid"; Flags: uninsdeletevalue

[Run]
Filename: "{app}\Nid.exe"; Description: "Lancer Nid"; Flags: nowait postinstall skipifsilent
Filename: "{app}\Nid.exe"; Flags: nowait skipifnotsilent; Check: Updating

[Code]
// Mise à jour lancée depuis l'application : elle se rouvre ensuite, et les choix faits depuis (raccourci, démarrage) sont gardés.
function Updating(): Boolean;
begin
  Result := ExpandConstant('{param:relaunch|0}') = '1';
end;

function Fresh(): Boolean;
begin
  Result := not Updating();
end;
