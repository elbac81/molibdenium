; Tonedraw - o instalador Tonedraw-Setup.exe (Inno Setup 6; https://jrsoftware.org/isinfo.php).
; Pedido do utilizador (13/12/2026): «não andar a descompactar zips»: um .exe que se descarrega e
; se abre, como os outros programas. Sem perguntas: só a autorização do Windows (o plugin VST3 vai
; para a pasta comum dos VST3) e a barra de progresso; no fim abre o Tonedraw.
;
; Monta-se a partir da pasta que o montar-zip.ps1 deixa em distribuir\saida\Tonedraw:
;   iscc /DVersao=0.78.0 distribuir\tonedraw.iss   ->   distribuir\saida\Tonedraw-Setup.exe
; (o fluxo «Versão» faz isto). O programa fica onde o zip e a atualização automática o põem
; (%LOCALAPPDATA%\Programs\Tonedraw), para a atualização dentro do programa continuar a funcionar.

#ifndef Versao
  #define Versao "0.0.0"
#endif

[Setup]
AppId={{6D2CA910-F98D-4820-BFCD-7FA86D775AE9}
AppName=Tonedraw
AppVersion={#Versao}
AppVerName=Tonedraw {#Versao}
AppPublisher=Tonedraw
AppPublisherURL=https://tonedraw.com/
AppSupportURL=https://tonedraw.com/
AppUpdatesURL=https://tonedraw.com/
VersionInfoVersion={#Versao}
DefaultDirName={localappdata}\Programs\Tonedraw
UsedUserAreasWarning=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
; Sem páginas para responder: só a de instalar, com a barra.
DisableWelcomePage=yes
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
DisableFinishedPage=yes
ShowLanguageDialog=no
LanguageDetectionMethod=uilanguage
WizardStyle=modern
SetupIconFile=instalador.ico
; (v1.18) No fim avisa o Windows de que os ícones mudaram (SHChangeNotify): depois da 1.17, com o ícone novo dentro do programa, o
; atalho e a barra de tarefas continuavam a mostrar o antigo, guardado na memória de ícones do Windows (queixa do utilizador).
ChangesAssociations=yes
UninstallDisplayIcon={app}\Tonedraw.exe
UninstallDisplayName=Tonedraw
CloseApplications=yes
RestartApplications=no
OutputDir=saida
OutputBaseFilename=Tonedraw-Setup
Compression=lzma2/max
SolidCompression=yes

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "pt"; MessagesFile: "compiler:Languages\Portuguese.isl"

[Files]
Source: "saida\Tonedraw\Tonedraw.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "saida\Tonedraw\Tonedraw-NAM-AVX2.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist
Source: "saida\Tonedraw\LEIA-ME.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "saida\Tonedraw\LICENCAS.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "saida\Tonedraw\LICENSE-AGPL-3.0.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "saida\Tonedraw\Tonedraw.vst3\*"; DestDir: "{commoncf64}\VST3\Tonedraw.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
; Os modelos NAM e as IR livres que vêm com o programa (v0.99): o programa copia-os para
; Documentos\Tonedraw na primeira vez que abre. Só se o fluxo «Versão» os descarregou.
Source: "saida\Modelos\*"; DestDir: "{app}\Modelos"; Flags: ignoreversion recursesubdirs createallsubdirs skipifsourcedoesntexist

[InstallDelete]
; As versões com os nomes antigos (os presets passam para Documentos\Tonedraw quando o programa abrir;
; os dois plugins juntos apareciam repetidos no programa de gravação).
Type: filesandordirs; Name: "{commoncf64}\VST3\Guitar for Idiots.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Molibdenium.vst3"
Type: filesandordirs; Name: "{localappdata}\Programs\Guitar for Idiots"
Type: filesandordirs; Name: "{localappdata}\Programs\Molibdenium"
Type: files; Name: "{userdesktop}\Guitar for Idiots.lnk"
Type: files; Name: "{userdesktop}\Molibdenium.lnk"
Type: files; Name: "{userprograms}\Guitar for Idiots.lnk"
Type: files; Name: "{userprograms}\Molibdenium.lnk"
; O instalador antigo (zip) punha um DESINSTALAR.bat; agora desinstala-se pelas Definições do Windows.
Type: files; Name: "{app}\DESINSTALAR.bat"

[Icons]
Name: "{userdesktop}\Tonedraw"; Filename: "{app}\Tonedraw.exe"; WorkingDir: "{app}"
Name: "{userprograms}\Tonedraw"; Filename: "{app}\Tonedraw.exe"; WorkingDir: "{app}"

[Run]
; No fim abre o Tonedraw sozinho, como o utilizador (não como administrador).
Filename: "{app}\Tonedraw.exe"; WorkingDir: "{app}"; Flags: nowait runasoriginaluser skipifsilent
