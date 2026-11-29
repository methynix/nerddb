# NerdDB v0.1 Specification

NerdDB is a lightweight, embedded, append-only key-value storage engine written in pure C with zero external dependencies. It is inspired by the Bitcask architecture.

## 1. Architecture Overview
* **Storage:** Single append-only binary log file (`data.mdb`).
* **Index:** In-memory open-addressing hash map (`key -> byte offset` in `data.mdb`).
* **Durability:** Synchronous writes to disk via `fsync()` on every mutation.
* **Recovery:** Sequential log replay on startup to rebuild the in-memory index.

## 2. CLI Interface
* `nerddb set <key> <value>` : Appends a key-value pair to the log and updates the index.
* `nerddb get <key>`         : Looks up the byte offset in RAM and reads the value from disk.
* `nerddb del <key>`         : Appends a tombstone record and removes the key from the index.
* `nerddb compact`           : Rewrites only live keys to a new log file and replaces the old one.

## 3. On-Disk Record Format (Binary, Little-Endian)
Every record appended to `data.ndb` follows this exact byte layout:

| Field      | Size (Bytes) | Description                                      |
|------------|--------------|--------------------------------------------------|
| `crc`      | 4            | CRC32 checksum of the remaining fields           |
| `flags`    | 1            | `0x00` = Live record, `0x01` = Tombstone (Delete)|
| `key_size` | 4            | Length of the key in bytes (`uint32_t`)          |
| `val_size` | 4            | Length of the value in bytes (`uint32_t`)        |
| `key`      | `key_size`   | Raw key bytes (no null terminator on disk)       |
| `value`    | `val_size`   | Raw value bytes (empty if tombstone)             |

## 4. Guarantees & Limits (v0.1)
* **Time Complexity:** $O(1)$ writes, $O(1)$ reads (single disk seek), $O(N)$ startup recovery.
* **Max Key Size:** 4 KB
* **Max Value Size:** 1 MB
* **Concurrency:** Single-process only (v0.1).

make
./nerddb set lang C
./nerddb get lang
ls -la data.ndb