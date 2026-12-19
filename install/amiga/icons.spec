# Workbench-Icons der Installationsschublade (make dist-amiga), Format
# siehe core/tools/mkicon.py. Positionen: Mitte des Icons minus 18.
.                          drawer  drawer    win=60,30,540,220
Install-AmiOwnCloud        project install   tool=Installer tt=APPNAME=AmiOwnCloud tt=MINUSER=AVERAGE tt=DEFUSER=AVERAGE pos=72,6
Uninstall-AmiOwnCloud      project uninstall tool=C:IconX tt=WINDOW=CON:0/20/640/200/Uninstall-AmiOwnCloud/CLOSE/WAIT pos=262,6
ReadMe                     project doc       tool=SYS:Utilities/MultiView pos=422,6
Docs                       drawer  drawer    win=80,50,420,100 pos=42,70
C                          drawer  drawer    win=80,50,460,100 pos=132,70
Examples                   drawer  drawer    win=80,50,520,160 pos=222,70
Storage                    drawer  drawer    win=80,50,300,100 pos=322,70
LICENSE                    project doc       tool=SYS:Utilities/MultiView pos=42,132
THIRD-PARTY-NOTICES        project doc       tool=SYS:Utilities/MultiView pos=192,132
Install-AmiOwnCloud.shell  project doc       tool=C:IconX tt=WINDOW=CON:0/20/640/300/Install-AmiOwnCloud/CLOSE/WAIT pos=372,132

Docs/AmiOwnCloud.guide     project guide     tool=SYS:Utilities/MultiView pos=40,6
Docs/AmiOwnCloud_english.guide project guide tool=SYS:Utilities/MultiView pos=232,6
C/AmiOwnCloudPrefs         tool    prefs-owncloud     stack=32768 pos=52,6
C/AmiOwnCloudSync          tool    sync-owncloud      stack=65536 tt=DONOTWAIT tt=CX_POPKEY=ctrl%20alt%20a pos=202,6
C/AmiOwnCloudSyncPrefs     tool    syncprefs-owncloud     stack=32768 pos=362,6
Examples/amiowncloud.cfg.example      project doc tool=SYS:Utilities/MultiView pos=112,6
Examples/AmiOwnCloudSync.cfg.example  project doc tool=SYS:Utilities/MultiView pos=362,6
Examples/amiowncloud-sync.cfg.example project doc tool=SYS:Utilities/MultiView pos=112,70
Examples/OWNCLOUD.mountlist           project doc tool=SYS:Utilities/MultiView pos=362,70
Storage/DOSDrivers         drawer  drawer    win=80,50,300,100 pos=82,6
Storage/DOSDrivers/OWNCLOUD project mount    tool=C:Mount pos=82,6
# Symbol fuer das Laufwerk, je nach Workbench-Aufloesung. Disk-Icons zeigt
# Workbench in Schubladen nicht an; die Skripte Symbol-* tragen dasselbe
# Bild und kopieren das passende nach OWNCLOUD:Disk.info
Storage/Icons/Disk-640x256 disk    disk-owncloud solo
Storage/Icons/Disk-640x512 disk    disk-owncloud:full solo
Storage/Icons/Disk-RTG     disk    disk-owncloud:rtg solo
Storage/Icons/Symbol-640x256 project disk-owncloud tool=C:IconX tt=WINDOW=CON:40/60/560/80/Symbol/CLOSE/WAIT pos=52,6
Storage/Icons/Symbol-640x512 project disk-owncloud:full tool=C:IconX tt=WINDOW=CON:40/60/560/80/Symbol/CLOSE/WAIT pos=192,6
Storage/Icons/Symbol-RTG     project disk-owncloud:rtg tool=C:IconX tt=WINDOW=CON:40/60/560/80/Symbol/CLOSE/WAIT pos=332,6
Storage/Icons              drawer  drawer    win=80,50,460,120 pos=192,6

# Dieselben Programm-Icons fuer 640x512 und in Farbe (icon.library ab
# OS 3.5) zum Austauschen; die normalen oben sind fuer 640x256
Icons/640x512/AmiOwnCloudPrefs      tool prefs-owncloud:full solo stack=32768 pos=52,6
Icons/640x512/AmiOwnCloudSync       tool sync-owncloud:full solo stack=65536 tt=DONOTWAIT tt=CX_POPKEY=ctrl%20alt%20a pos=192,6
Icons/640x512/AmiOwnCloudSyncPrefs  tool syncprefs-owncloud:full solo stack=32768 pos=332,6
Icons/RTG/AmiOwnCloudPrefs      tool prefs-owncloud:rtg solo stack=32768 pos=52,6
Icons/RTG/AmiOwnCloudSync       tool sync-owncloud:rtg solo stack=65536 tt=DONOTWAIT tt=CX_POPKEY=ctrl%20alt%20a pos=192,6
Icons/RTG/AmiOwnCloudSyncPrefs  tool syncprefs-owncloud:rtg solo stack=32768 pos=332,6
Icons/640x512              drawer  drawer    win=80,50,460,100 pos=62,6
Icons/RTG                  drawer  drawer    win=80,50,460,100 pos=172,6
Icons                      drawer  drawer    win=80,50,300,100 pos=422,70
