# The reference install

Every address in `docs/` is for this build.

| what | value | how |
|---|---|---|
| version | 1.16.4 | `changelog.txt`, first line; `log.txt`: `LOADING AC VERSION : 1.16.4 (x64)` |
| Steam build id | 14923034 | `steamapps/appmanifest_244210.acf`, `buildid` |
| depot 244211 manifest | 4950336537810395690 | the same file, `InstalledDepots` |
| location | CrossOver bottle `assettocorsa`: `drive_c/Program Files (x86)/Steam/steamapps/common/assettocorsa` (`Game Files` points here) | |

## Hashes (SHA-256)

| file | size | sha256 |
|---|---|---|
| `acs.exe` | 22 890 776 | `0df569c840f8303f7018f7891085e3a4c22cf93fb19327c6a0b85325cea23fd1` |
| `acs.pdb` | 69 218 304 | `80f5afbba6a83d8bf2e51d26a6f69379f13870808296042fdcc9960dac6a51e4` |
| `acs_x86.exe` | 21 895 384 | `f01a5451d9414ed89801e441835657008fd006d93991b23c1965a6f08d98a26f` |
| `acs_x86.pdb` | 59 895 808 | `2411e03cf0823f58168cffde9f70da9fb4aacf8c08b3b5140d5554283a827d61` |
| `acShowroom.exe` | 17 253 888 | `df528dc60f8ed55aa303373cea2c7f73f58fc9539112fa20a2b95656daace0f8` |
| `acShowroom.pdb` | 12 840 960 | `26c7781ba22d4e49b7b5da593df08ab54b4f09c03c98b0265595359cf0fca8ed` |
| `AssettoCorsa.exe` | 5 364 224 | `8b97c18c2d0c8a3bd182f0064e09d29e4f287d6c97a995fdb5b06e1a925ed645` |
| `server/acServer` | | `09abb6ae684fe5a0ed268213622c21ad74bb7df2e6de596349c75a9afb38bb07` |
| `server/acServer.exe` | | `e786e4903373600a21a5f325f08fef53c234c268f78ea030b059fbfe40c4cb03` |

Command: `shasum -a 256 <files>` in the install.

## Content

| what | count | how |
|---|---|---|
| cars | 180 | `ls content/cars \| wc -l` |
| tracks | 21 | `ls content/tracks \| wc -l` |
| `.kn5` files | 1089 | `find content -name '*.kn5' \| wc -l` |
| `data.acd` | 178 | `find content/cars -name data.acd \| wc -l` |
| unpacked `data/` folders | 0 | `find content/cars -maxdepth 2 -type d -name data \| wc -l` |

Two cars have no `data.acd` — which ones, and how they load, is not checked.
