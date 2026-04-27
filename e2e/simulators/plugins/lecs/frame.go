package lecs

import (
	"errors"
	"fmt"
	"strconv"
)

// Protocol constants mirror drivers/lecs/protocol/lecs_packet.cpp.
const (
	SOI       byte = 0x7E
	EOI       byte = 0x0D
	FixedLen       = 18 // bytes of framing excluding data payload
	LenStart       = 9  // first byte of the LENGTH field
	LenBytes       = 4  // LENGTH is 4 ASCII-hex chars
	DataStart      = 13 // first byte of DATA
	ChkBytes       = 4  // CHECKSUM is 4 ASCII-hex chars
)

// Frame is the parsed view of a LECS read/write frame (both directions share
// the layout – only the meaning of CID1/CID2 differs between request and
// response). All numeric fields are the decoded value, not the ASCII digits.
type Frame struct {
	Ver     byte
	Addr    byte
	CID1    byte
	CID2    byte // aka RTN in responses
	Length  int  // length of Data in bytes
	Data    []byte
}

// Encode serialises f as a LECS frame:
//
//	0x7E <VER:2> <ADDR:2> <CID1:2> <CID2:2> <LEN:4> <DATA> <CHK:4> 0x0D
//
// VER/ADDR/CID1/CID2 are two uppercase ASCII hex characters each, LEN is
// the LENGTH checksum-prefixed length (see LecsLen) and CHK is the 4-char
// ASCII-hex two's-complement of the sum of bytes [1..end-of-data].
func (f Frame) Encode() []byte {
	payload := f.Data
	if payload == nil {
		payload = []byte{}
	}
	total := FixedLen + len(payload)
	buf := make([]byte, total)
	buf[0] = SOI
	hex2(buf[1:3], f.Ver)
	hex2(buf[3:5], f.Addr)
	hex2(buf[5:7], f.CID1)
	hex2(buf[7:9], f.CID2)
	LecsLen(len(payload), buf[LenStart:LenStart+LenBytes])
	copy(buf[DataStart:DataStart+len(payload)], payload)

	chkStart := DataStart + len(payload)
	chk := Checksum(buf[1:chkStart])
	copy(buf[chkStart:chkStart+ChkBytes], chk)
	buf[chkStart+ChkBytes] = EOI
	return buf
}

// Decode parses a single complete frame. Returns (frame, error); error is
// non-nil for structural problems (wrong sentinels, bad checksum, too
// short). Callers that need to distinguish "partial" from "broken" should
// gate on ErrTooShort.
func Decode(buf []byte) (Frame, error) {
	if len(buf) < FixedLen {
		return Frame{}, ErrTooShort
	}
	if buf[0] != SOI {
		return Frame{}, fmt.Errorf("lecs: want SOI 0x7E, got 0x%02X", buf[0])
	}
	if buf[len(buf)-1] != EOI {
		return Frame{}, fmt.Errorf("lecs: want EOI 0x0D, got 0x%02X", buf[len(buf)-1])
	}
	ver, err := unhex2(buf[1:3])
	if err != nil {
		return Frame{}, fmt.Errorf("lecs: bad ver: %w", err)
	}
	addr, err := unhex2(buf[3:5])
	if err != nil {
		return Frame{}, fmt.Errorf("lecs: bad addr: %w", err)
	}
	c1, err := unhex2(buf[5:7])
	if err != nil {
		return Frame{}, fmt.Errorf("lecs: bad cid1: %w", err)
	}
	c2, err := unhex2(buf[7:9])
	if err != nil {
		return Frame{}, fmt.Errorf("lecs: bad cid2: %w", err)
	}
	dataLen, err := decodeLecsLen(buf[LenStart : LenStart+LenBytes])
	if err != nil {
		return Frame{}, err
	}
	if len(buf) != FixedLen+dataLen {
		return Frame{}, fmt.Errorf("lecs: length field %d, frame bytes %d (expect %d)",
			dataLen, len(buf), FixedLen+dataLen)
	}
	chkStart := DataStart + dataLen
	wantChk := Checksum(buf[1:chkStart])
	gotChk := buf[chkStart : chkStart+ChkBytes]
	if string(wantChk) != string(gotChk) {
		return Frame{}, fmt.Errorf("lecs: checksum %s != %s", string(gotChk), string(wantChk))
	}
	return Frame{
		Ver:    ver,
		Addr:   addr,
		CID1:   c1,
		CID2:   c2,
		Length: dataLen,
		Data:   append([]byte(nil), buf[DataStart:chkStart]...),
	}, nil
}

// ErrTooShort is returned by Decode when the buffer does not yet contain a
// full frame. Framing callers should keep reading until EOI and try again.
var ErrTooShort = errors.New("lecs: frame too short")

// Checksum implements the xboard "checksum" algorithm with bigendian=true,
// the only mode LECS uses. It computes the 16-bit two's complement of the
// unsigned sum of src bytes and encodes it as 4 uppercase ASCII hex chars.
func Checksum(src []byte) []byte {
	var sum uint32
	for _, b := range src {
		sum += uint32(b)
	}
	sum = ((^sum) + 1) & 0xFFFF
	hi := byte(sum >> 8)
	lo := byte(sum & 0xFF)
	out := make([]byte, 4)
	hex2(out[0:2], hi)
	hex2(out[2:4], lo)
	return out
}

// LecsLen mirrors drivers/lecs/protocol/lecs_packet.cpp's LecsLen. It packs
// a 12-bit length and a 4-bit modulo-16 two's-complement checksum (MSB) into
// four uppercase ASCII hex characters written into buf.
func LecsLen(length int, buf []byte) {
	if len(buf) != 4 {
		panic("lecs: LecsLen requires 4-byte buffer")
	}
	sum := ((length >> 8) & 0xF) + ((length >> 4) & 0xF) + (length & 0xF)
	sum = (^sum + 1) & 0xF
	packed := (sum << 12) | (length & 0xFFF)
	hex1(buf, byte((packed>>12)&0xF))
	hex1(buf[1:], byte((packed>>8)&0xF))
	hex1(buf[2:], byte((packed>>4)&0xF))
	hex1(buf[3:], byte(packed&0xF))
}

// decodeLecsLen is the inverse: returns length (lower 12 bits) and verifies
// that the 4-bit checksum (upper nibble) matches.
func decodeLecsLen(buf []byte) (int, error) {
	if len(buf) != 4 {
		return 0, fmt.Errorf("lecs: length field must be 4 bytes")
	}
	v, err := strconv.ParseUint(string(buf), 16, 32)
	if err != nil {
		return 0, fmt.Errorf("lecs: length field %q is not hex", string(buf))
	}
	chk := int((v >> 12) & 0xF)
	length := int(v & 0xFFF)
	sum := ((length >> 8) & 0xF) + ((length >> 4) & 0xF) + (length & 0xF)
	sum = (^sum + 1) & 0xF
	if chk != sum {
		return 0, fmt.Errorf("lecs: length checksum %X != %X", chk, sum)
	}
	return length, nil
}

// hex1 writes the single uppercase ASCII hex digit for nibble (0..15) into
// buf[0]. Panics if nibble >= 16.
func hex1(buf []byte, nibble byte) {
	if nibble < 10 {
		buf[0] = '0' + nibble
	} else {
		buf[0] = 'A' + (nibble - 10)
	}
}

// hex2 writes the two uppercase ASCII hex digits of b into buf[0..2].
func hex2(buf []byte, b byte) {
	hex1(buf[0:], b>>4)
	hex1(buf[1:], b&0xF)
}

// unhex2 inverts hex2.
func unhex2(buf []byte) (byte, error) {
	if len(buf) != 2 {
		return 0, fmt.Errorf("unhex2 wants 2 bytes")
	}
	v, err := strconv.ParseUint(string(buf), 16, 16)
	if err != nil {
		return 0, err
	}
	return byte(v), nil
}
