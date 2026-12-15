// UDP packet handling: idMsgChannel::Process (sequence numbers, fragment reassembly, reliable
// message queue) on a stream of packets, then the idBitMsg readers the async client/server apply to
// the reassembled payload (ReadString, ReadDeltaDict, ReadNetadr, ReadDir, delta readers).
// Input: a sequence of packets, each prefixed by a 2-byte little-endian length.
#include "fuzz_env.h"
#include "idlib/BitMsg.h"
#include "idlib/Dict.h"
#include "framework/async/MsgChannel.h"

// sys/ network pieces the channel references: log-message address formatting and the UDP port,
// which only the send path (never taken here) uses. No socket is ever opened.
const char *Sys_NetAdrToString(const netadr_t a) { return "fuzz"; }
idPort::idPort() {}
idPort::~idPort() {}
void idPort::SendPacket(const netadr_t, const void *, int) {}

static void ReadPayload(const idBitMsg &m) {
	char str[MAX_STRING_CHARS];
	netadr_t adr;
	idDict base, dict;
	base.Set("name", "player");
	int old = 0;
	for (int i = 0; i < 64 && m.GetRemainingReadBits() > 0; i++) {
		switch (m.ReadByte() & 15) {
		case 0: m.ReadString(str, sizeof(str)); break;
		case 1: dict.Clear(); m.ReadDeltaDict(dict, &base); break;
		case 2: m.ReadNetadr(&adr); break;
		// The game reads directions with a fixed width: ReadDir(9) (Player.cpp) or ReadDir(24)
		// (Entity.cpp, Projectile.cpp); BitsToDir requires 6 <= numBits <= 32.
		case 3: m.ReadDir(m.ReadBits(1) ? 24 : 9); break;
		case 4: old = m.ReadDeltaInt(old); break;
		case 5: m.ReadDeltaFloat(1.0f, 5, 10); break;
		case 6: old = m.ReadDeltaIntCounter(old); break;
		case 7: m.ReadFloat(); break;
		case 8: m.ReadBits(m.ReadBits(5) + 1); break;
		case 9: old = m.ReadDeltaShortCounter(old); break;
		case 10: m.ReadByteAlign(); break;
		case 11: dict.Clear(); m.ReadDeltaDict(dict, NULL); break;
		default: m.ReadData(str, m.ReadByte()); break;
		}
	}
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	FuzzEnvInit();
	netadr_t adr;
	memset(&adr, 0, sizeof(adr));
	adr.type = NA_IP;
	adr.port = 27666;
	try {
		idMsgChannel *ch = new idMsgChannel;
		ch->Init(adr, 1);
		int time = 0;
		size_t off = 0;
		static byte pkt[MAX_MESSAGE_SIZE];
		static byte rel[MAX_MESSAGE_SIZE];
		while (off + 2 <= size) {
			size_t len = data[off] | (data[off + 1] << 8);
			off += 2;
			if (len > size - off) len = size - off;
			if (len > sizeof(pkt)) len = sizeof(pkt);
			memcpy(pkt, data + off, len);
			off += len;
			idBitMsg msg;
			msg.Init(pkt, sizeof(pkt));
			msg.SetSize((int)len);
			msg.BeginReading();
			int seq = 0;
			time += 50;
			if (ch->Process(adr, time, msg, seq)) {
				ReadPayload(msg);
				idBitMsg r;
				r.Init(rel, sizeof(rel));
				while (ch->GetReliableMessage(r)) {
					r.BeginReading();
					ReadPayload(r);
					r.Init(rel, sizeof(rel));
				}
			}
		}
		delete ch;
	} catch (idException &) {
	}
	return 0;
}
