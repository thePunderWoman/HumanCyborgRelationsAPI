/*
List the WAV files on the vocalizer's SD card, with each file's number,
length and name. Needs vocalizer firmware v7 or later; older firmware
doesn't answer the list query.

The vocalizer replies to one list entry at a time, so this asks for entry 0,
waits for the reply, then asks for the next, until it gets the end of the list.
*/

#include <hcr.h>

HCRVocalizer HCR(&Serial1, 9600);

long nextIndex = 0;
bool waiting = false;
bool done = false;
unsigned long requestedAt = 0;

void printEntry(const HCRWAVInfo &info)
{
  if (info.index != nextIndex) return;   // a stale or unrelated reply
  waiting = false;

  if (!info.exists()) {
    Serial.println("-- end of list --");
    done = true;
    return;
  }

  Serial.print(info.index);
  Serial.print(": #");
  Serial.print(info.number);
  Serial.print("  ");
  if (info.duration < 0) {
    Serial.print("(unsupported format)");
  } else {
    Serial.print(info.duration);
    Serial.print(" ms");
  }
  Serial.print("  ");
  Serial.println(info.name);
  nextIndex++;
}

void setup()
{
  Serial.begin(115200);
  HCR.begin();
  HCR.onWAVInfo(printEntry);
  delay(500);
}

void loop()
{
  HCR.update();

  if (done) return;

  // Ask for the next entry, and ask again if a reply hasn't come within 1 s.
  if (!waiting || millis() - requestedAt > 1000) {
    HCR.RequestWAVInfo(nextIndex);
    requestedAt = millis();
    waiting = true;
  }
}
