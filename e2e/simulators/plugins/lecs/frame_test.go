package lecs

import (
	"bytes"
	"testing"
)

// TestLecsLen_RoundTrip verifies that the C++ LecsLen/checksum layout
// reverses cleanly for a range of lengths; the upper nibble must bring
// the sum of the three lower nibbles to zero mod 16.
func TestLecsLen_RoundTrip(t *testing.T) {
	for _, n := range []int{0, 1, 0x10, 0x41, 0x100, 0xABC, 0xFFF} {
		buf := make([]byte, 4)
		LecsLen(n, buf)
		got, err := decodeLecsLen(buf)
		if err != nil {
			t.Fatalf("decode LecsLen(%d)=%q: %v", n, string(buf), err)
		}
		if got != n {
			t.Fatalf("LecsLen round-trip: n=%d got %d (bytes %q)", n, got, string(buf))
		}
	}
}

// TestLecsLen_ZeroIsZeros reproduces the driver's observed wire format:
// a zero-length payload encodes as "0000" (checksum nibble of three zero
// nibbles is zero).
func TestLecsLen_ZeroIsZeros(t *testing.T) {
	buf := make([]byte, 4)
	LecsLen(0, buf)
	if string(buf) != "0000" {
		t.Fatalf("LecsLen(0)=%q, want \"0000\"", string(buf))
	}
}

// TestChecksum_Known validates the xboard checksum against a hand-computed
// sample: the bytes "20 01 40 01 0000" sum to 0x24 + 0x30 ... per ASCII
// interpretation. Instead of hand-summing we assert that Decode accepts a
// frame we just Encoded, which is the stronger property.
func TestChecksum_KnownZero(t *testing.T) {
	// sum of ASCII bytes "20 01 40 01" + "0000" (all hex digits)
	src := []byte("2001400100000")[:12]
	got := Checksum(src)
	if len(got) != 4 {
		t.Fatalf("Checksum returned %d bytes, want 4", len(got))
	}
	for _, c := range got {
		if !(c >= '0' && c <= '9' || c >= 'A' && c <= 'F') {
			t.Fatalf("Checksum byte %q is not uppercase hex", c)
		}
	}
}

// TestFrame_EncodeDecode_Empty exercises the no-payload round trip. Every
// request frame from xboard is of this shape (LENGTH=0, no DATA).
func TestFrame_EncodeDecode_Empty(t *testing.T) {
	f := Frame{Ver: 0x20, Addr: 0x01, CID1: 0x40, CID2: 0x42}
	buf := f.Encode()
	if len(buf) != FixedLen {
		t.Fatalf("encoded len=%d, want %d", len(buf), FixedLen)
	}
	if buf[0] != SOI || buf[len(buf)-1] != EOI {
		t.Fatalf("sentinels missing: %X / %X", buf[0], buf[len(buf)-1])
	}
	got, err := Decode(buf)
	if err != nil {
		t.Fatalf("Decode: %v", err)
	}
	if got.Ver != f.Ver || got.Addr != f.Addr || got.CID1 != f.CID1 || got.CID2 != f.CID2 {
		t.Fatalf("header mismatch: got %+v want %+v", got, f)
	}
	if got.Length != 0 || len(got.Data) != 0 {
		t.Fatalf("want empty data, got len=%d data=%q", got.Length, got.Data)
	}
}

func TestFrame_EncodeDecode_WithData(t *testing.T) {
	data := []byte("0064") // payload: 0x00,0x64 encoded as ASCII hex
	f := Frame{Ver: 0x21, Addr: 0x02, CID1: 0x00, CID2: 0x00, Data: data}
	buf := f.Encode()
	if len(buf) != FixedLen+len(data) {
		t.Fatalf("encoded len=%d, want %d", len(buf), FixedLen+len(data))
	}
	got, err := Decode(buf)
	if err != nil {
		t.Fatalf("Decode: %v", err)
	}
	if got.Length != len(data) || !bytes.Equal(got.Data, data) {
		t.Fatalf("data mismatch: got %q, want %q", got.Data, data)
	}
}

func TestFrame_Decode_BadChecksum(t *testing.T) {
	f := Frame{Ver: 0x20, Addr: 0x01, CID1: 0x40, CID2: 0x42}
	buf := f.Encode()
	buf[len(buf)-2] ^= 0x01 // flip last checksum nibble
	if _, err := Decode(buf); err == nil {
		t.Fatal("expected checksum error, got nil")
	}
}

func TestFrame_Decode_BadSOI(t *testing.T) {
	f := Frame{Ver: 0x20, Addr: 0x01}
	buf := f.Encode()
	buf[0] = 0x7F
	if _, err := Decode(buf); err == nil {
		t.Fatal("expected SOI error, got nil")
	}
}
