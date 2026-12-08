# Files of DDNet: skins, assets, maps, demos and settings

Status: built. On by default in canary and dev builds, off by default in stable until it is switched on there (`Switch`).

A player who comes from DDNet keeps what they have there: the client reads the user folder of DDNet, so skins, game,
emoticon, particle, HUD and entity assets, maps, downloaded maps and demos are there without copying anything, and on the
first start the settings, binds, profiles, chat binds and war list of DDNet are taken over. Nothing in the DDNet folder is
ever changed. Nothing here uses the network.

## Which folder

The user folder of DDNet, as DDNet itself finds it (`fs_storage_path("DDNet")`):

| System | Folder |
| --- | --- |
| macOS | `~/Library/Application Support/DDNet` |
| Windows | `%APPDATA%\DDNet` |
| Linux | `$XDG_DATA_HOME/ddnet`, or `~/.local/share/ddnet` |

The client's own folder stays `KoG-Client` (`KOG_STORAGE_NAME`). If there is no DDNet folder, nothing changes.

## How it is found: one more search path, the last one, read only

`src/engine/shared/storage.cpp` adds the DDNet folder as `$DDNETDIR` after the paths of the client: its own folder, its
data, the current folder. A file is taken from the first path that has it, and a folder listing shows every path once per
name. So:

- the client's own files always win: its settings, its data (fonts, the KoG logo, languages, the default game assets) and
  anything it downloaded. A `game.png` or `fonts/` that someone copied into the DDNet folder does not change the KoG look;
- what only DDNet has is found: `assets/game/<name>.png` for `cl_asset_game`, skins, downloaded skins and maps, maps,
  demos, ghosts, editor files, menu themes in the user folder.

Read only, whatever a caller asks: `RemoveFile`, `RemoveFolder`, `RenameFile` and `CreateFolder` refuse the DDNet path and
log `not changing '<name>': it is in the DDNet folder, which this client only reads`. Deleting or renaming a demo of DDNet
in the demo browser therefore fails instead of changing DDNet's folder. Writing was already only possible to the client's
own folder (`OpenFile` with `IOFLAG_WRITE` takes `TYPE_SAVE` or an absolute path only).

Not read from there, because these files are only ever read from the client's own folder (`TYPE_SAVE`): the device key
(`kog_device.key`), the trust list, the KoG master list and its state, the updater state, the DDNet info cache and the
custom communities. A file in the DDNet folder cannot stand in for any of them.

Only the client adds the path, and only with the standard paths: a `storage.cfg` decides alone (it can name `$DDNETDIR`).

## Settings on the first start

In a canary or dev build: the settings files are looked up with the normal search. On a first start the client's folder has
none, so the ones of
DDNet are run: `settings_ddnet.cfg`, `settings_tclient.cfg`, `tclient_profiles.cfg`, `tclient_chatbinds.cfg`,
`tclient_warlist.cfg` (whichever exist). When the client closes it saves its settings into its own folder, and from then on
those are used. The log says so at the start: `No settings in "<KoG folder>" yet: the settings of DDNet in "<DDNet folder>"
are read at this start and saved here.`

In a stable build the switch is off by default, and on a first start there are no settings yet that could turn it on, so
nothing of DDNet is read. The log says how to get it: `No settings in "<KoG folder>" yet. To use the files of DDNet in
"<DDNet folder>": cl_kog_ddnet_files 1, restart, then kog_import_ddnet.`

What follows from that:

- A player with DDNet settings counts as a returning player: `cl_show_welcome 0` comes with them, so there is no welcome
  popup and their favorite communities stay as they are (KoG is not added; `cl_kog_default_community` only acts on a
  really first start).
- Settings that this client does not have (for example `tc_translate_target`, the chat translation was removed) are
  dropped with a console line; TClient profiles are saved in the format of the TClient this client is based on.
- A menu theme of DDNet that is in DDNet's program files and not in its user folder (`cl_menu_map "bluefade"`) is not
  found, and the menu falls back to the default background.
- The favorite communities survived only because of a fix in `serverbrowser.cpp`: without the info file of this client
  (it is downloaded a moment later) the browser had only the community "none" and removed every favorite as unknown.

## Taking over DDNet's settings later: `kog_import_ddnet`

For a player whose client folder has settings already. In the console (F1):

```
kog_import_ddnet
```

- `settings_ddnet.cfg` and `settings_tclient.cfg` of DDNet are run over the current settings, so what DDNet sets wins and
  what it does not set (the KoG settings among them: theme, login, update channel) stays.
- Of `tclient_profiles.cfg`, `tclient_chatbinds.cfg` and `tclient_warlist.cfg` only the lines that the client's own file
  does not have are run, each once: nothing is listed twice and nothing of either list is lost. (TClient writes its default
  war groups into every war list, so "only when the client's list is empty" would never take a war list.) A profile that
  this client and DDNet's newer TClient write in two forms (DDNet's has four more empty fields) can be listed twice.
- Before a file is changed it is copied to `<name>.before-ddnet-import`, once: a second import keeps the copy from before
  the first. To go back, rename the copies to the old names while the client is closed.
- The settings are saved at once. Some (window size, fullscreen, sound device) only act after a restart.

The import reads the DDNet folder only while it is in the search: with `cl_kog_ddnet_files 0` it says so and changes
nothing. Set the switch to 1, restart, then import.

## Switch

| Setting | Default | Effect |
| --- | --- | --- |
| `cl_kog_ddnet_files` | 1 in canary and dev, 0 in stable (`KOG_DDNET_FILES_DEFAULT`, like `KOG_LOGIN_DEFAULT`) | From the next start 1 searches the DDNet folder and 0 does not (`UseDDNetPath` after the settings are loaded). Until then the default of the channel decides, which only matters on a first start: a canary or dev build reads DDNet's settings then, a stable build does not |

## Code and merge points

New: `src/engine/shared/kog_ddnet_import.{h,cpp}` (the import, testable without a console), `src/test/kog_ddnet_files_test.cpp`.

| Upstream file | Change | Size |
| --- | --- | --- |
| `src/engine/storage.h` | `DDNetPath()`, `UseDDNetPath()`, the test factory `CreateTempStorageWithDDNetPath` | 8 lines |
| `src/engine/shared/storage.cpp` | `m_aDDNetDir`, `m_DDNetPath`, `$DDNETDIR` in `AddPath`, the path for the client in `Init`, `Writable()` in four functions, `FindDDNetDirectory`, `DDNetPath`, `UseDDNetPath`, the factory, the first start log line | about 90 lines |
| `CMakeLists.txt` | `KOG_DDNET_FILES_DEFAULT` next to the other defaults of the channel | 2 lines |
| `src/engine/client/client.cpp`, `client.h` | the command `kog_import_ddnet`, the switch after the settings are loaded | about 20 lines |
| `src/engine/client/serverbrowser.cpp` | `CleanFilters` keeps the filters while only the community "none" is known | 3 lines |
| `src/engine/shared/config_variables_kog.h` | `cl_kog_ddnet_files` | 1 line |

The `CleanFilters` fix is an upstream bug (DDNet never shows it, because its settings and its info cache are always in one
folder); it is worth reporting there.

## Tests

`src/test/kog_ddnet_files_test.cpp`, on real folders: the DDNet folder is the last path, the client's own file wins over
DDNet's, a DDNet skin is listed with the DDNet path's type; nothing in the DDNet folder is removed, renamed or created, and a
write goes to the client's folder; the switch takes the path out and puts it back as the last path with the same type, and
puts nothing in without a DDNet folder; the import runs DDNet's files from the DDNet path, skips a
line the client's list already has (and a line DDNet lists twice), keeps a copy once, makes no copy when a list has
nothing new, and saves once; without a DDNet folder it does nothing.

## Verified, and not

Verified on macOS (Apple M5) with an APFS clone of a real DDNet folder (2.1 GB: 3094 skins, 1327 asset files, 1099
downloaded maps, 139 demos) in a temporary home: the five settings files of DDNet are run on the first start and saved into
the client's folder; 91 of 94 settings and all 64 binds equal DDNet's after the save (the rest: `ui_page`, which the client
resets while it has no community info, the favorite communities before the fix, and `tc_translate_target`); not one file of
the DDNet folder changed (`find -newer`).

A stable build, on macOS with a small DDNet folder in a temporary home (2026-12-08): on a first start nothing of DDNet is
read and the log names the switch; with `cl_kog_ddnet_files 1` the DDNet folder is the last path from the next start and
`kog_import_ddnet` takes its settings over and keeps a copy; with 0 the import refuses and changes nothing. The DDNet
folder did not change in any of the runs.

Not verified: Windows and Linux (the folder names are those of `fs_storage_path`, which DDNet uses for the same folder); a
DDNet folder on another drive or a network share; a player with a `storage.cfg`.
