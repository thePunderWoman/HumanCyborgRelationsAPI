// Host-side tests for the <QLn> WAV list query (firmware v7):
// RequestWAVInfo's outbound frame, hcrParseWAVInfo, and replies arriving
// through update().
//
//   ./test/native/run.sh

#include <Arduino.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "hcr.h"

unsigned long mock_millis = 0;
HardwareSerial Serial;

namespace {

struct CaptureTransport : HCRTransport {
    std::vector<std::string> sent;
    bool send(const char *command) override {
        sent.push_back(command);
        return true;
    }
};

int failures = 0;

void check(bool ok, const char *what) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) failures++;
}

struct Fixture {
    HardwareSerial port;
    CaptureTransport transport;
    HCRVocalizer hcr;
    Fixture() : hcr(&port, 9600) {
        hcr.begin(0);   // 0 ms refresh: update() only receives, never sends <QD>
        hcr.setExternalTransport(&transport);
    }
    // Feed a reply from the device and let update() consume all of it.
    void reply(const std::string &bytes) {
        port.inbound += bytes;
        while (port.available()) hcr.update();
    }
};

std::vector<HCRWAVInfo> received;
void record(const HCRWAVInfo &info) { received.push_back(info); }

void test_request_frame() {
    Fixture f;
    f.hcr.RequestWAVInfo(0);
    f.hcr.RequestWAVInfo(42);
    f.hcr.RequestWAVInfo(99999);
    check(f.transport.sent.size() == 3, "indexes 0, 42, 99999 all send");
    check(f.transport.sent[0] == "<QL0>", "index 0 sends <QL0>");
    check(f.transport.sent[1] == "<QL42>", "index 42 sends <QL42>");
    check(f.transport.sent[2] == "<QL99999>", "index 99999 sends <QL99999>");
}

void test_request_out_of_range_sends_nothing() {
    Fixture f;
    f.hcr.RequestWAVInfo(-1);
    f.hcr.RequestWAVInfo(100000);
    check(f.transport.sent.empty(), "indexes outside 0..99999 send nothing");
}

void test_parse_entry() {
    HCRWAVInfo info;
    bool ok = hcrParseWAVInfo("QL,3,12,1500,0012 beep.wav", info);
    check(ok, "well-formed reply parses");
    check(info.index == 3, "index is echoed");
    check(info.number == 12, "number 0012 parses as 12");
    check(info.duration == 1500, "duration is 1500 ms");
    check(info.name == "0012 beep.wav", "name is the full file name");
    check(info.exists(), "entry exists");
}

void test_parse_name_with_commas() {
    HCRWAVInfo info;
    check(hcrParseWAVInfo("QL,0,7,250,0007 yes, no, maybe.wav", info),
          "reply with commas in the name parses");
    check(info.name == "0007 yes, no, maybe.wav", "commas stay in the name");
}

void test_parse_unsupported_format() {
    HCRWAVInfo info;
    check(hcrParseWAVInfo("QL,1,20,-1,0020 8bit.WAV", info), "duration -1 parses");
    check(info.duration == -1, "duration is -1 for unsupported files");
    check(info.exists(), "an unsupported file still exists");
}

void test_parse_past_end() {
    HCRWAVInfo info;
    check(hcrParseWAVInfo("QL,9,-1,-1,", info), "past-the-end reply parses");
    check(info.index == 9, "past-the-end index is echoed");
    check(info.number == -1 && info.duration == -1, "number and duration are -1");
    check(info.name == "", "name is empty");
    check(!info.exists(), "past-the-end entry does not exist");
}

void test_parse_rejects_malformed() {
    HCRWAVInfo info;
    info.index = 77;
    check(!hcrParseWAVInfo("QL,1,2,3", info), "missing name field is rejected");
    check(!hcrParseWAVInfo("QL,1,,3,x.wav", info), "empty number is rejected");
    check(!hcrParseWAVInfo("QL,a,2,3,x.wav", info), "non-numeric index is rejected");
    check(!hcrParseWAVInfo("QF,1,2,3,x.wav", info), "other replies are rejected");
    check(!hcrParseWAVInfo("QL", info), "bare QL is rejected");
    check(!hcrParseWAVInfo(nullptr, info), "null is rejected");
    check(info.index == 77, "a rejected reply leaves the entry untouched");
}

void test_reply_through_update() {
    Fixture f;
    check(f.hcr.GetWAVInfo().index == -1, "no entry before a reply");
    f.reply("<QL,0,12,1500,0012 beep.wav>");
    const HCRWAVInfo &info = f.hcr.GetWAVInfo();
    check(info.index == 0 && info.number == 12, "reply is stored by update()");
    check(info.name == "0012 beep.wav", "stored name is the full file name");
}

void test_callback_gets_each_entry() {
    Fixture f;
    received.clear();
    f.hcr.onWAVInfo(record);
    f.reply("<QL,0,12,1500,0012 beep.wav>\n<QL,1,13,-1,0013 a,b.wav>\n<QL,2,-1,-1,>");
    check(received.size() == 3, "callback runs once per reply");
    check(received[1].name == "0013 a,b.wav", "second entry keeps its comma");
    check(!received[2].exists(), "third entry marks the end of the list");

    f.hcr.onWAVInfo(nullptr);
    f.reply("<QL,0,12,1500,0012 beep.wav>");
    check(received.size() == 3, "no callback after it is cleared");
}

void test_other_replies_do_not_touch_entry() {
    Fixture f;
    f.reply("<QL,4,5,6,0005 x.wav>");
    f.reply("<QF,10>");
    check(f.hcr.GetWAVInfo().index == 4, "a QF reply leaves the WAV entry alone");
    check(f.hcr.GetWAVCount() == 10, "and still sets the WAV count");
}

}  // namespace

int main() {
    test_request_frame();
    test_request_out_of_range_sends_nothing();
    test_parse_entry();
    test_parse_name_with_commas();
    test_parse_unsupported_format();
    test_parse_past_end();
    test_parse_rejects_malformed();
    test_reply_through_update();
    test_callback_gets_each_entry();
    test_other_replies_do_not_touch_entry();
    printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
