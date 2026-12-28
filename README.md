# serial_library

Next steps, 

You've built most of the sending side of a serial protocol.
  All 31 tests pass, but nothing opens a serial port yet, and
  there's no receive path.

  ┌───────────────────┬─────────────────────────────────────┐
  │       Piece       │               Status                │
  ├───────────────────┼─────────────────────────────────────┤
  │ COBS              │ Done, rejects malformed input       │
  │ encode/decode     │                                     │
  ├───────────────────┼─────────────────────────────────────┤
  │ CRC-8             │ Done, matches the published check   │
  │                   │ value                               │
  ├───────────────────┼─────────────────────────────────────┤
  │                   │ Works, but messageID, sequenceNum   │
  │ Building a packet │ and flag are always 0               │
  │                   │ (Packet/Packet.cpp:25-31)           │
  ├───────────────────┼─────────────────────────────────────┤
  │ Parsing received  │                                     │
  │ bytes into a      │ Missing                             │
  │ packet            │                                     │
  ├───────────────────┼─────────────────────────────────────┤
  │ Splitting         │                                     │
  │ incoming bytes    │ Missing                             │
  │ into frames       │                                     │
  ├───────────────────┼─────────────────────────────────────┤
  │ Opening, reading  │                                     │
  │ and writing a     │ Missing                             │
  │ port              │                                     │
  └───────────────────┴─────────────────────────────────────┘

  What I'd make: a live link to a microcontroller

  An Arduino, ESP32 or Pico streams sensor readings to your Mac,
  and your Mac sends commands back, such as "LED on" or "sample
  at 50 Hz". This uses what you've already designed:
  - messageID picks the message type, such as sensor reading,
    command or ack.
  - sequenceNum reveals dropped packets.
  - CRC and COBS let the link recover from noise or from
    connecting mid-stream.

  Once that works, you could add file transfer or firmware
  upload with acks and retries, or a live plot of the readings.

  Build order

  1. Set the header fields: let callers pass messageID,
     sequenceNum and flag to setPayload.
  2. Parse packets: add something like
     Packet::deserialize(bytes) that checks the size, length
     field and CRC.
  3. Add a FrameReader: read() can return half a packet or three
     at once. Collect bytes until 0x00, then decode. If a frame
     is bad or too long, drop it and resume after the next
     0x00.
  4. Add a SerialPort class: wrap open, termios, read and write,
     and close the port in the destructor.
  5. Test without hardware: openpty() gives you a fake serial
     port on your Mac, so two ends can talk to each other.
  6. Connect a real board. I only see the Mac's built-in ports
     right now, so no board seems to be connected.

  Steps 1-3 are plain logic you can test the way you already do.
  FrameReader is the most interesting part, and I'd start there
  or with parsing.

  Worth knowing

  - Microcontroller support: std::vector, std::span and C++23
    may not work on a small Arduino such as the Uno. An ESP32 or
    Pico is a much easier fit.
  - CRC strength: CRC-8 misses about 1 in 256 randomly corrupted
    packets. That's fine for sensor readings, but use CRC-16
    for file or firmware transfer.
  - Git cleanup: the three compiled test programs aren't
    ignored, so add them to .gitignore before you commit.

  Do you have a board, and if so, which one? If not, we can
  build it all against the fake port. I can also either write
  the next piece with you or just guide you while you write it.