package main

import (
	"bytes"
	"context"
	"encoding/binary"
	"net"
	"strconv"
	"testing"
)

func infoFixture() []byte {
	b := new(bytes.Buffer)
	b.WriteByte(1)
	binary.Write(b, binary.LittleEndian, uint16(4))
	binary.Write(b, binary.LittleEndian, uint16(50))
	for _, s := range []string{"ZS", "Zombie Survival", "RU"} {
		binary.Write(b, binary.LittleEndian, uint32(len(s)))
		b.WriteString(s)
	}
	return b.Bytes()
}
func TestServerQueryHumanCountSeparateFromNPCs(t *testing.T) {
	conn, e := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if e != nil {
		t.Fatal(e)
	}
	defer conn.Close()
	go func() {
		for i := 0; i < 2; i++ {
			b := make([]byte, 1024)
			n, addr, e := conn.ReadFromUDP(b)
			if e != nil {
				return
			}
			if n != 11 {
				return
			}
			payload := infoFixture()
			if b[10] == 'r' {
				rules := map[string]string{"coop_humans": "2", "coop_human_limit": "10", "coop_npcs": "2", "coop_version": "0.3.0", "coop_state": "ready", "allowed_clients": "0.3.7, 0.3.DL", "coop_instance": sessionInstance("fixture")}
				buf := new(bytes.Buffer)
				binary.Write(buf, binary.LittleEndian, uint16(len(rules)))
				for k, v := range rules {
					buf.WriteByte(byte(len(k)))
					buf.WriteString(k)
					buf.WriteByte(byte(len(v)))
					buf.WriteString(v)
				}
				payload = buf.Bytes()
			}
			conn.WriteToUDP(append(b[:11], payload...), addr)
		}
	}()
	out, e := queryServer(context.Background(), "127.0.0.1", strconv.Itoa(conn.LocalAddr().(*net.UDPAddr).Port))
	if e != nil {
		t.Fatal(e)
	}
	if out.Humans != 2 || out.HumanLimit != 10 || out.NPCs != 2 || out.MaxSlots != 50 || out.AllowedClients != "0.3.7, 0.3.DL" || out.Instance != sessionInstance("fixture") {
		t.Fatal(out)
	}
}
func TestRejectMalformedServerPackets(t *testing.T) {
	for _, data := range [][]byte{nil, {0, 1}, append(infoFixture(), 0)} {
		if _, e := parseInfo(data); e == nil {
			t.Fatal("bad info accepted")
		}
	}
	for _, data := range [][]byte{{1, 0, 255}, {255, 255}, {0, 0, 1}} {
		if _, e := parseRules(data); e == nil {
			t.Fatal("bad rules accepted")
		}
	}
}
