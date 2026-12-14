# filenamesearch KIO worker (copy for Windows)

Dolphin searches with the `filenamesearch:` KIO worker when Baloo is not
available. The worker is part of kio-extras, whose build leaves it out on
Windows (`if (NOT WIN32 AND NOT APPLE AND USE_DBUS)`), so Dolphin's search
fails there with "Invalid protocol 'filenamesearch'".

The files in this folder are copied from kio-extras **26.08.3**
(`filenamesearch/` and `common/udsentry_compat.h`) and are built only on
Windows, into `<plugins>/kf6/kio/kio_filenamesearch.dll`.

## Changes to the copy

- `kio_filenamesearch.cpp`
  - The D-Bus call that loads the kded module is left out on Windows. That
    module (which keeps the results of an open search up to date) is not
    built here.
  - `searchDir()` tested whether a folder is readable with the path of its
    URL. For a local folder on Windows that is `/C:/folder/`, which is not
    a file path, so no folder was ever searched. It now uses
    `QUrl::toLocalFile()`.
  - Links to folders are only followed into the search folder or the home
    folder, using local file paths (the rule of later kio-extras versions).
- `kio_filenamesearch.h`: `searchDir()` has the `searchRoot` parameter that
  this rule needs.
- `CMakeLists.txt` is new. The kded module, the tests and the external
  search script (ripgrep, not used on Windows by the worker) are not copied.

## Not available in this copy

- Searching file contents with the external script; contents are searched
  by the worker itself (text files only).
- Live updates of the results while files change.
