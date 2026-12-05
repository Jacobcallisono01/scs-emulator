# SPS Rev. E (1990) ↔ SCS link — draft 0.2 (SCS 0.5)

This is a proposed adapter specification, not an electrical schematic. Existing SPS revisions 1982/1983/1985/1987/1988 do not expose link registers. Rev E (1990) uses an optional cable to SCS front controller port 2; port 1 remains available for a regular controller. SCS controller 2 is reserved while the emulated adapter is configured. No additional CPU RAM/VRAM is allocated; the link controller has a separate 64-byte receive FIFO in the emulator design. The host implementation is UDP, not a bit-accurate physical serial bus. No link boot ROM or automatic transfer protocol is assumed.

## CPU-visible registers

SPS `SRC` with register pair $C0, $D0, or $E0, then `RDR`/`WRR`:

| Port | Read | Write |
|---|---|---|
| C | received byte low nibble | transmit byte low nibble |
| D | received byte high nibble | transmit byte high nibble |
| E | status | command strobes |

Status bit 0: receive FIFO nonempty. Bit 1: transport configured (not proof a peer is connected). Bit 2: overflow or local send error. Bit 3 reserved. Writing E bit 0 transmits the staged C/D byte; bit 1 pops a byte from RX FIFO into the read latch (zero if empty); bit 2 clears overflow. Send/receive staging separate. On revisions before E or when disabled reads return zero and commands have no effect. No automatic IRQ; poll status. Cartridge programs should use timeouts. Link ROM test deliberately waits indefinitely for peer.

SCS memory-mapped registers (I/O overlay enabled):

| Address | Read | Write |
|---|---|---|
| $3FEE | pop one byte (zero if empty) | send one byte |
| $3FEF | same status bits as SPS | bit 2 clears overflow |

The old SCS 0.2 link ROM addresses `$3FD5/$3FD6` are **not aliases**: those locations now belong to VRAM_SIZE and CHR_LO. Rebuild older SCS link cartridges with the new addresses. No change to the SPS protocol or SPS ROMs. In SCS F8 Settings choose Connect / change SPS peer and enter the SPS IPv4 address. Disconnect restores controller 2. Configuration is not persistent.

## Physical adapter proposal

Use separate transmit/receive signal paths and a common ground, a hardware serial controller, a slow starting bitrate such as 2400 baud 8N1, and an identification mechanism to distinguish a link adapter from a normal controller. Exact connector pinout, voltage levels, cable detection, current protection, ESD protection and timing are deliberately not assigned: the SCS controller connector has not been finalized. Do not connect real ports based on this draft alone. Use independently powered systems, do not directly join power rails. A framed, checksummed protocol with acknowledgments is recommended for file transfer; the demo only exchanges one byte.

## Virtual cable (same Debian host)

Terminal 1:
```
cd scs-emulator
make
SCS_LINK_PEER=127.0.0.1 ./scs examples/link_echo.scs
```
Terminal 2:
```
cd SPS_0.3
python3 sps.py examples/link.rom --revision E --link-peer 127.0.0.1
```

SPS sends A5; the SCS cartridge returns bitwise complement 5A. SPS halts with R0:R1=5:A; use Debug → Dump registers and memory to inspect. The SCS demo has no graphical output. UDP ports 40404 (SPS) and 40405 (SCS). Transport accepts only one-byte packets from configured peer IP and source port. Default bind address is loopback. UDP delivery is not guaranteed and there is no security/encryption; use only a trusted local network.

For Android across a trusted LAN, start SCS with `SCS_LINK_BIND=0.0.0.0 SCS_LINK_PEER=PHONE_IP ./scs examples/link_echo.scs`; in SPS Potaburu choose Rev E, Menu → SCS link, enter PC IP, then open included link ROM. Allow UDP 40405 in PC firewall for the phone if necessary. Android uses a worker thread to avoid network I/O on the main thread. Android app integration itself has not been run on a device.
