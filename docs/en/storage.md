# USB and SD File Management

[Handbook](README.md) | [Deutsch](../de/storage.md)

Applies to the [current firmware matrix](versions.md).
## Availability and Selection
Only the two supported P4 MCU profiles expose this manager, not S3. Use the native host connection, not automatically the USB-UART programming port. Set any host jumper according to the exact carrier.
Up to four compatible USB mass-storage devices through a suitable hub plus one SD card are supported. One drive is the active operation target; SD does not consume a USB slot. Respect hub/device power requirements.
Start with backed-up FAT32 media. USB detected is not the same as filesystem Ready. Select by label, capacity and identity. Logical drive numbers are not physical port numbers.
## Files and Folders
Open USB / SD or the header storage icon. Expand/collapse the tree, choose a directory and search/filter/sort. Upload/download, create folders, rename files/folders and move within the same drive.
Existing destinations are not overwritten; a folder cannot move into itself. Folder deletion requires an empty directory. There is no recycle bin, recursive deletion, formatting or cross-drive copy/move.
The bounded listing contains up to 128 files and 64 directories through six levels. Truncation does not mean other files were deleted. Keep names below 96 bytes and full paths below 384 bytes. Avoid prohibited leading characters and traversal components.
## Save and Load OFE Data
For backups, traces, diagnostics, profiles or hardware files, choose the corresponding export, target drive/folder and filename. Exports are not restricted to a fixed OFE directory.
Load from USB/SD opens a contextual picker. Profiles/hardware files first become editor drafts. Backup restore and MCU/module/C6 installation remain separate explicit actions with their usual checks.
An extension alone establishes neither validity nor the right firmware architecture. Browser import/export without removable storage remains available.
## Limits and Transfers
The old blanket 6 MiB ordinary-file transfer limit is removed. The VFS offset currently limits ordinary files to 2147483647 bytes; free space/filesystem may impose lower limits. Firmware, profiles, backups and audio have their own smaller import limits.
Displayed transfer rate and ETA are measured end-to-end, not theoretical USB/SD link rates. Compare the same medium, file and connection. A fast link does not guarantee a particular HTTP write speed.
## Safe Removal and Errors
Wait for completion and use Eject before unplugging. Do not change drive, power or connection during writes. An interrupted browser upload may leave a temporary file; inspect the correct medium. Errors must not silently redirect operations to another drive.
If Windows cannot open a medium, first check another port, direct connection and drive state instead of formatting immediately. Developer-mode USB diagnostics distinguish root link, configuration, MSC and mounting.
Do not rely on one medium as the only backup. Protect credentials contained in OFE backups.
