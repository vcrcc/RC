# RCOM — Lab 2 (Part 1): FTP Download Application

Simple FTP client in C implementing **RFC 959** (Passive Mode, Binary transfer) and **RFC 1738** URL syntax.

## Build

```bash
make          # builds ./download with -Wall -Wextra -Werror -O2
make asan     # builds ./download_asan with AddressSanitizer + UBSan
make zip      # generates lab2_download.zip (download.c, Makefile, README.md) for Moodle
make clean    # removes build artifacts
```

Standalone compilation also works directly:

```bash
gcc -Wall -Wextra -Werror -O2 download.c -o download
```

## Usage

```bash
./download ftp://[<user>:<password>@]<host>[:<port>]/<url-path>
```

- When `<user>:<password>@` is omitted, defaults to `anonymous` / `anonymous@`.
- Saves the downloaded file with its basename in the current working directory (CWD).
- On failure, prints the failing phase (`[URL Parse]`, `[DNS Resolution]`, `[Control Connection]`, `[Greeting]`, `[Login USER]`, `[Login PASS]`, `[TYPE I]`, `[Passive Mode]`, `[PASV]`, `[Data Connection]`, `[RETR]`, `[Data Transfer]`, `[File Save]`, `[Transfer Complete]`) and removes the temporary file without touching any pre-existing local file.
- Socket and protocol helpers may also report `[TCP Connect]`, `[FTP Reply]`, or `[FTP Send]`.
- Interrupting a download with Ctrl+C or SIGTERM may leave a hidden `.download_tmp_*` file in the current working directory.

## Examples

### NetLab Demo Server (I322)
```bash
./download ftp://ftp.netlab.fe.up.pt/pipe.txt
./download ftp://ftp.netlab.fe.up.pt/pub/teste.txt
./download ftp://ftp.netlab.fe.up.pt/pub/ubuntu-26.04-desktop-amd64.iso
./download ftp://rcom:rcom@ftp.netlab.fe.up.pt/var/ftp/pipe.txt
```

### Public Test Servers
```bash
./download ftp://demo:password@test.rebex.net/readme.txt
./download ftp://mirrors.up.pt/debian/README
./download ftp://ftp.up.pt/pub/archlinux/archive/iso/arch-0.8-base-i686.iso
```

## Protocol Flow

1. Parse URL (RFC 1738) and resolve `<host>` via `gethostbyname()`.
2. Open TCP control socket (`port 21` or explicit `:port`) and read `220` greeting (supports multi-line replies).
3. Authenticate via `USER` (`331`/`230`) and `PASS` (`230`).
4. Switch to binary transfer mode via `TYPE I` (`200`).
5. Enter passive mode via `PASV` (`227`), compute `port = p1 * 256 + p2`, and open TCP data socket.
6. Request file via `RETR <url-path>` (`125`/`150` only), with automatic `RETR /<url-path>` retry on `550` for ProFTPD absolute paths.
7. Stream data in 64 KB chunks with 64-bit byte counters (supports files > 4 GB) into a temporary file, validate against the size announced in `150` (when present), close data socket, verify `226`/`250`, atomically `rename()` to final filename (preserving existing files on error), and send `QUIT`.
