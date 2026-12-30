# serial_library

A C++23 library for sending and receiving packets over a serial port. It is meant for a live link between a Mac and a microcontroller, and has only been tested against a simulated port so far.

## Parts

| Class | Purpose |
| --- | --- |
| `Packet` | Builds and parses packets |
| `CRC` | CRC-8/SAE-J1850 checksum |
| `COBSEncode` | Encodes packets so that `0x00` only marks the end of a frame |
| `FrameReader` | Collects received bytes into decoded frames, dropping corrupt ones |
| `SerialPort` | Opens, configures, reads and writes a serial port |

## Packet format

| Message ID | Length | Sequence number | Flag | Payload | CRC |
| --- | --- | --- | --- | --- | --- |
| 1 byte | 1 byte | 1 byte | 1 byte | 0-248 bytes | 1 byte |

The CRC covers the header and payload. The whole packet is COBS encoded before it is sent.

## Tests

Needs macOS, Homebrew and GoogleTest:

```sh
brew install googletest
make test
```

## Next steps

- Test with a real board
- Stream sensor readings to the Mac and send commands back
