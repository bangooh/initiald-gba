// Initial D GBA: synchronous 2-player transport for the GBA Wireless Adapter.
// The MIT headers in rfu/ come from gba-link-connection v8.0.5 as shipped
// in bangooh/diablo-gba, commit 67d433e0bd9d006201ec605592b4950f540f4d1c.
// No serial IRQ handler, DMA channel, timer or C++ runtime is needed.
// The freestanding ROM links with compiler-rt, without GCC's Thumb-1
// switch helpers. Apply this to the header-only driver as well.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("no-jump-tables", "no-tree-loop-distribute-patterns")
#endif
#include "rfu/_link_common.hpp"
// The link script places writable initializers in scarce IWRAM. Keep the
// library's diagnostic tags immutable and leave the upstream files intact.
#undef LINK_VERSION_TAG
#define LINK_VERSION_TAG inline constexpr const char*
#include "rfu/LinkRawWireless.hpp"

inline void *operator new(__SIZE_TYPE__, void *where) noexcept { return where; }

namespace {
using Radio = LinkRawWireless;
using U16 = unsigned short;
constexpr U16 gameId = 0x4984;
constexpr char gameName[LINK_RAW_WIRELESS_MAX_GAME_NAME_LENGTH] = "INITIAL D W2";
constexpr char nickname[] = "DRIVER1";
static_assert(sizeof(gameName) <= LINK_RAW_WIRELESS_MAX_GAME_NAME_LENGTH + 1);
static_assert(sizeof(nickname) <= LINK_RAW_WIRELESS_MAX_USER_NAME_LENGTH + 1);
static_assert(sizeof(unsigned) == 4 && sizeof(U16) == 2);
static_assert(Radio::MAX_TRANSFER_BYTES_CLIENT >= 16);

enum Phase : unsigned char {
    Off, Detected, ScanSetup, ScanStart, Searching, ScanEnd, Connect, Joining,
    HostSetup, Advertise, HostStart, HostId, Hosting, Paired, Failed
};
Phase phase;
unsigned char local;
alignas(Radio) unsigned char storage[sizeof(Radio)];
Radio *radio;

bool sameSlot() {
    const auto expected = local ? Radio::State::CONNECTED : Radio::State::SERVING;
    return radio->getState() == expected && radio->currentPlayerId() == local;
}

bool connected() {
    if (phase != Paired) return false;
    if (sameSlot()) return true;
    // A failed data command resets the cached player ID to zero. Never
    // send a guest payload as a host, even for the first retry.
    if (!radio->restoreExistingConnection()) return false;
    if (sameSlot()) return true;
    phase = Failed;
    return false;
}

// Scan before opening a room. No ROM timer, libc random generator or
// changes to the game's RNG. An idle RFU can have ID 0: fold in its newly
// assigned ID again after advertising, even when both entry seeds match.
unsigned randomState;
int roomId;
unsigned char waitFrames, pollsLeft;

unsigned jitter() {
    unsigned x = randomState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    randomState = x;
    return x >> 16;
}

bool mixDevice() {
    Radio::SystemStatusResponse status;
    if (!radio->getSystemStatus(status)) return false;
    randomState ^= status.deviceId + 0x9e3779b9u;
    if (!randomState) randomState = 1;
    return true;
}

// Keep the large command response off the stack of subsequent SPI calls.
__attribute__((noinline)) int findRoom() {
    const auto rooms = radio->sendCommand(Radio::COMMAND_BROADCAST_READ_POLL);
    if (!rooms.success) return -2;
    constexpr unsigned stride = LINK_RAW_WIRELESS_BROADCAST_RESPONSE_LENGTH;
    unsigned i = 0;
    for (; i + stride <= rooms.dataSize; i += stride) {
        const unsigned *room = rooms.data + i;
        // Only the first client slot of a W2 room can be used.
        if (((room[0] >> 16) & 255) != 0 || (room[1] & 65535) != gameId)
            continue;
        const auto *name = reinterpret_cast<const unsigned char *>(room + 1) + 2;
        unsigned j = 0;
        while (j < sizeof(gameName) && name[j] == gameName[j]) ++j;
        if (j == sizeof(gameName)) return static_cast<U16>(room[0]);
    }
    return i == rooms.dataSize ? -1 : -2;
}

int paired(unsigned char slot) {
    local = slot;
    if (!sameSlot()) return -1;
    phase = Paired;
    return 1 + local;
}

int advance(unsigned seed) {
    if (phase == Paired) return 1 + local;
    if (phase == Off || phase == Failed) return -1;
    if (waitFrames) {
        --waitFrames;
        return 0;
    }

    switch (phase) {
    case Detected:
        randomState = seed;
        if (!mixDevice()) return -1;
        phase = ScanSetup;
        break;
    case ScanSetup:
        if (!radio->setup(5)) return -1;
        phase = ScanStart;
        break;
    case ScanStart:
        if (!radio->broadcastReadStart()) return -1;
        phase = Searching;
        pollsLeft = 6 + (jitter() & 7);
        waitFrames = 3;
        break;
    case Searching:
        roomId = findRoom();
        if (roomId < -1) return -1;
        if (roomId < 0 && --pollsLeft) {
            waitFrames = 3;
            break;
        }
        phase = ScanEnd;
        break;
    case ScanEnd:
        // 0x1D and 0x1E can each return four full broadcasts. Spread
        // those reads and the join request over separate driving frames.
        if (!radio->broadcastReadEnd()) return -1;
        phase = roomId < 0 ? HostSetup : Connect;
        break;
    case Connect:
        if (!radio->connect(static_cast<U16>(roomId))) return -1;
        phase = Joining;
        pollsLeft = 30;
        break;
    case Joining: {
        Radio::ConnectionStatus status;
        if (!radio->keepConnecting(status)) {
            if (status.phase != Radio::ConnectionPhase::ERROR) return -1;
            // A peer can close its room between the scan and the join.
            phase = ScanSetup;
            break;
        }
        if (status.phase == Radio::ConnectionPhase::STILL_CONNECTING) {
            if (!--pollsLeft) return -1;
            waitFrames = 3;
            break;
        }
        if (status.assignedClientNumber != 0) return -1;
        if (!radio->finishConnection() || radio->currentPlayerId() != 1) {
            // Recover a late rejection only if the RFU is actually idle.
            Radio::SystemStatusResponse now;
            if (!radio->getSystemStatus(now) ||
                now.adapterState != Radio::State::AUTHENTICATED) return -1;
            // A rejected slot can be cached as a nonzero player ID by
            // finishConnection. Clear only the local cache before hosting.
            radio->_resetState();
            phase = ScanSetup;
            break;
        }
        return paired(1);
    }
    case HostSetup:
        if (!radio->setup(2)) return -1;
        phase = Advertise;
        break;
    case Advertise:
        if (!radio->broadcast(gameName, nickname, gameId)) return -1;
        phase = HostStart;
        break;
    case HostStart:
        // HostId runs next frame, so no synchronous scanline wait here.
        if (!radio->startHost(false)) return -1;
        phase = HostId;
        break;
    case HostId:
        if (!mixDevice()) return -1;
        phase = Hosting;
        pollsLeft = 19 + (jitter() & 15);
        waitFrames = 2;
        break;
    case Hosting: {
        Radio::PollConnectionsResponse clients;
        if (!radio->pollConnections(clients)) return -1;
        const bool arrived = clients.connectedClientsSize != 0;
        if (!arrived && --pollsLeft) {
            waitFrames = 3;
            break;
        }
        if (arrived && (clients.connectedClientsSize != 1 ||
                        clients.connectedClients[0].clientNumber != 0)) return -1;
        const U16 first = clients.connectedClients[0].deviceId;
        // EndHost returns the final guest list, including a join that
        // raced the last empty poll. Never rescan over that connection.
        if (!radio->endHost(clients)) return -1;
        if (!clients.connectedClientsSize) {
            phase = ScanSetup;
            break;
        }
        if (clients.connectedClientsSize != 1 ||
            clients.connectedClients[0].clientNumber != 0 ||
            (arrived && clients.connectedClients[0].deviceId != first)) return -1;
        return paired(0);
    }
    default:
        return -1;
    }
    return 0;
}
} // namespace

extern "C" {
void rfStop83(void) {
    if (radio) {
        if (phase != Off && radio->isActive()) {
            if (radio->getState() == Radio::State::SEARCHING)
                radio->broadcastReadEnd();
            radio->bye();
        }
        radio->deactivate();
        radio->~Radio();
        radio = nullptr;
    }
    phase = Off;
    waitFrames = pollsLeft = 0;
    local = 0;
    // Match linkClose29's passive cable state, including clearing only IF.SIO.
    Link::_REG_RCNT = 0x8000;
    Link::_REG_SIOCNT = 0;
    *reinterpret_cast<Link::vu16*>(0x04000202) = 0x0080;
}

int rfProbe83(void) {
    rfStop83();
    radio = new (storage) Radio;
    if (!radio->activate(false)) {
        rfStop83();
        return 0;
    }
    phase = Detected;
    return 1;
}

int rfAuto84(unsigned seed) {
    int result = advance(seed);
    if (result < 0 && phase != Off) phase = Failed;
    return result;
}

int rfSend83(const U16 *words) {
    if (!words || !connected()) return 0;
    unsigned data[4];
    for (unsigned i = 0; i < 4; ++i)
        data[i] = words[2*i] | (static_cast<unsigned>(words[2*i + 1]) << 16);
    return radio->sendData(data, 4);
}

int rfRecv83(U16 *words) {
    if (!words || !connected()) return -1;
    // Validate the RFU byte counts before the generic API clamps an
    // oversized client field to 16. Only the peer's slot can have bytes.
    const auto frame = radio->sendCommand(Radio::COMMAND_RECEIVE_DATA);
    if (!frame.success) {
        radio->_resetState();
        return -1;
    }
    if (!frame.dataSize || (frame.dataSize == 1 && !frame.data[0])) return 0;
    constexpr unsigned counts = 0x0fffff7fu;
    if (frame.dataSize != 5 || (frame.data[0] & counts) != (local ? 16u : 16u << 8))
        return -1;
    for (unsigned i = 0; i < 4; ++i) {
        words[2*i] = static_cast<U16>(frame.data[i+1]);
        words[2*i+1] = static_cast<U16>(frame.data[i+1] >> 16);
    }
    return 1;
}
}
