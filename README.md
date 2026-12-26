RTorrent BitTorrent Client
========

Introduction
------------

A ncurses-based command line torrent client for high performance. 

Changes in this fork
--------------------

This fork ports the features of [rtorrent-ps-ch](https://github.com/chros73/rtorrent-ps-ch) on top of
[rakshasa/rtorrent](https://github.com/rakshasa/rtorrent) 0.16.32 (`e622107c`). Build and install it together with
[arkhan/libtorrent](https://github.com/arkhan/libtorrent); upstream libtorrent is not enough.

### Display

* `columns` layout for the download list, next to `full` and `compact`:
  `ui.torrent_list.layout.set = columns`. Columns are defined in `ui.column.render` and managed with
  `ui.column.hide/show/is_hidden/spec`, `ui.column.hidden.list`, `ui.column.sacrificial.list` and
  `ui.column.sacrificed.toggle`.
* `view.collapsed.toggle` uses the columns layout for a single view.
* Colors `ui.color.custom1` to `custom9` and `progress0` to `progress120`, dynamic color codes and `ui.canvas_color`.
* Traffic graph in the columns layout: `network.history.depth.set`, `network.history.sample`,
  `network.history.refresh`, `network.history.auto_scale`.
* Sizes in human readable units, up to EB in `convert.xb`. The Info panel is shown first.

### Keys

* `*` collapses the view, `/` toggles the optional columns, `F3` finds the next match.
* `^F` opens the find prompt (`ui.find.term`, `ui.find.next`). Use the right arrow to open a download.
* The layout key cycles through `full`, `compact` and `columns`.
* `ui.bind_key` and `ui.bind_key.verbose` bind commands to keys in the download list.

### Commands

* Strings and arrays: `string.shorten`, `array.at`, `array.size`.
* Conversion: `convert.group`, `convert.time_delta`, `convert.human_size`, `convert.magnitude`.
* Downloads: `d.custom.set_if_z/erase/toggle/as_value`, `d.parent_dir`, `d.message.alert`, `d.is_done`,
  `d.selected_size_bytes`, `d.eta.seconds`, `d.eta.time`.
* Trackers: `d.tracker_domain`, `d.tracker_alias`, `d.tracker_scrape.downloaded/complete/incomplete`,
  `trackers.alias.set_key`, `trackers.alias.items`.
* Disk space: `d.allocatable_size_bytes`, `d.is_enough_diskspace`, `f.is_fallocatable`, `f.is_fallocatable_file`,
  `f.set_fallocate`, `f.unset_fallocate`. With `system.file.allocate` set, a download that does not fit is not started.
* System: `system.has`, `system.has.list`, `system.has.public_methods`, `system.has.private_methods`,
  `system.client_version.as_value`, `system.random`, `system.colors.max/enabled/rgb`.
* UI and misc: `ui.focus.home/end/pgup/pgdn`, `throttle.names`, `log.messages`, `do`, `import.return`,
  silent `catch={false=, ...}` and printing of maps.
* Watch directories: `directory.watch.removed` (`d.stop`, `d.close` or `d.erase` when the `.torrent` is deleted) and
  extra commands for `directory.watch.added`. One directory cannot be watched both for removals and additions.
* Aliases for ps-ch configurations: `string.len/startswith/endswith`, `tied.start`, `untied.stop/close/remove`.

### Downloads

* `choke_group.*` and `d.group*` now apply to downloads. Automatic choke heuristics only affect the default group.
  The group of a download is not saved in the session.
* Partially done downloads (all wanted files finished) stop requesting from peers and fire
  `event.download.partially_done`; enabling files again fires `event.download.partially_restarted`.
  `d.complete` and `event.download.finished` still require every chunk.
* The `last_active` custom field records when a download last had peers.

### Not ported from ps-ch

* `schedule2` (removed upstream, use `schedule`).
* Views are not collapsed by default.
* The renaming of `tied.*`/`untied.*` (only aliases) and the removal of `d.*.choke_heuristics`.

To learn how to use rTorrent visit the [Wiki](https://github.com/rakshasa/rtorrent/wiki).

Download the [latest stable release](https://github.com/rakshasa/rtorrent/releases/latest)

Related Projects
----------------

* [https://github.com/rakshasa/rbedit](https://github.com/rakshasa/rbedit): A dependency-free bencode editor.

Donate to rTorrent development
------------------------------

* [Paypal](https://paypal.me/jarisundellno)
* [Patreon](https://www.patreon.com/rtorrent)
* [SubscribeStar](https://www.subscribestar.com/rtorrent)
* Bitcoin: 1MpmXm5AHtdBoDaLZstJw8nupJJaeKu8V8
* Ethereum: 0x9AB1e3C3d8a875e870f161b3e9287Db0E6DAfF78
* Litecoin: LdyaVR67LBnTf6mAT4QJnjSG2Zk67qxmfQ
* Cardano: addr1qytaslmqmk6dspltw06sp0zf83dh09u79j49ceh5y26zdcccgq4ph7nmx6kgmzeldauj43254ey97f3x4xw49d86aguqwfhlte


Help keep rTorrent development going by donating to its creator.


BUILDING
--------

Jump into the github cloned directory

```
cd rtorrent
```

## Install build dependencies

Install [libtorrent](https://github.com/rakshasa/libtorrent) with the same version rTorrent.

Generate configure scripts:

```
autoreconf -ivf
```

Optionally, generate man pages:

```
docbook2man rtorrent.1.xml
```

Man pages output to "doc/rtorrent.1".

RTorrent follows the development of [libtorrent](https://github.com/rakshasa/libtorrent) closely, and thus the versions must be in sync.

## USAGE

Refer to User Guide: https://github.com/rakshasa/rtorrent/wiki/User-Guide

## LICENSE

GNU GPL, see COPYING. "libtorrent/src/utils/sha_fast.{cc,h}" is
originally from the Mozilla NSS and is under a triple license; MPL,
LGPL and GPL. An exception to non-NSS code has been added for linking to OpenSSL as requested by Debian, though the author considers that library to be part of the Operative System and thus linking is allowed according to the GPL.

Use whatever fits your purpose, the code required to compile with
Mozilla's NSS implementation of SHA1 has been retained and can be
compiled if the user wishes to avoid using OpenSSL.

## DEPENDENCIES

* libcurl >= 7.12.0
* libtorrent = (same version)
* ncurses

## BUILD DEPENDENCIES

* libtoolize
* aclocal
* autoconf
* autoheader
* automake
