#pragma once

#ifndef HCRAPI_F
#define HCRAPI_F

#ifdef ARDUINO
#if (ARDUINO >= 100)
#include <Arduino.h>
#else
#include <WProgram.h>
#include <pins_arduino.h>
#endif
#endif

#include <string.h>
#if defined(ARDUINO_ARCH_AVR) || defined(ARDUINO_ARCH_PIC32)
#include <SoftwareSerial.h>
#else
// No SoftwareSerial on this architecture (e.g. ESP32). HCRVocalizer's
// SoftwareSerial code path is only reachable via the SoftwareSerial* /
// (rx,tx) constructors; this stand-in exists purely so those unconditional
// call sites elsewhere in this class still compile on architectures with no
// real SoftwareSerial implementation available. It's never instantiated for
// real there.
class SoftwareSerial {
public:
    SoftwareSerial() {}
    SoftwareSerial(int rx, int tx) {}
    void begin(long baud) {}
    bool available() { return false; }
    char read() { return 0; }
    void write(const char* s) {}
    void print(const String& s) {}
    void println(const char* s) {}
    operator bool() { return false; }
};
#endif
#include <Wire.h>

// Holds one reply frame from the vocalizer. 64 fits a full <QD> reply and a
// <QL> reply with a file name of up to about 38 characters; longer replies are
// cut off at this length.
#ifndef HCR_BUFFER_SIZE
#define HCR_BUFFER_SIZE 64
#endif

#ifndef HCR_BAUD_RATE
#define HCR_BAUD_RATE 9600
#endif

#ifndef HCR_I2C_RATE
#define HCR_I2C_RATE 400000
#endif

#define CONN_SERIAL0 0x00 //"Serial"
#define CONN_SERIAL1 0x01 //"Serial1"
#define CONN_SERIAL2 0x02 //"Serial2"
#define CONN_SERIAL3 0x03 //"Serial3"
#define CONN_SERIAL4 0x04 //"Serial4"
#define CONN_I2C     0x05 //"I2C"
#define CONN_I2C1    0x06 //"I2C1"
#define CONN_I2C2    0x07 //"I2C2"

#define HAPPY 0
#define SAD 1
#define MAD 2
#define SCARED 3
#define OVERLOAD 4

#define EMOTE_MODERATE 0
#define EMOTE_STRONG 1
#define FADE 1

#define CH_V 0
#define CH_A 1
#define CH_B 2

/*!
    @brief  Class that stores state and functions for interacting with
            Human Cyborg Relations Vocalizer and compatible devices.
*/
/*!
    @brief  Optional external transport for HCRVocalizer commands. When set
            via setExternalTransport(), outbound commands are offered to this
            transport first; if it returns true (handled), the local serial/
            I2C write is skipped. Lets a consuming project route commands
            over its own alternate link (e.g. a mesh network) without
            HCRVocalizer needing to know anything about that transport's
            concrete type.
*/
class HCRTransport
{
public:
    virtual ~HCRTransport() {}

    /**
     * @brief Offer a command to this transport.
     *
     * @param command the fully-formatted command string, as HCRVocalizer
     *        would otherwise write it to its configured serial/I2C link
     * @return true if this transport handled the command (skip the local
     *         write); false to fall back to the local serial/I2C link
     */
    virtual bool send(const char *command) = 0;
};

/*!
    @brief  One entry of the SD card's WAV file list, as reported by the
            vocalizer's <QLn> query (firmware v7 and later).
*/
struct HCRWAVInfo
{
    /** The list position that was asked for, echoed back; -1 until a reply arrives */
    long index = -1;
    /** The file's four-digit number (0012 gives 12), the number PlayWAV takes; -1 past the end of the list */
    int number = -1;
    /** Length in milliseconds, rounded down; -1 if the file isn't 16-bit 44.1 kHz PCM or its header can't be read */
    long duration = -1;
    /** The full file name, e.g. "0012 beep.wav"; empty past the end of the list */
    String name;

    /** True if this entry names a file, false if the index was past the end of the list */
    bool exists() const { return number >= 0; }
};

/**
 * @brief Parse a <QL> reply into an HCRWAVInfo.
 *
 * @param reply the reply without its angle brackets, e.g.
 *        "QL,0,12,1500,0012 beep.wav". File names may contain commas, so
 *        everything after the fourth comma is the name.
 * @param out filled in on success, untouched otherwise
 * @return true if reply is a well-formed QL reply
 */
bool hcrParseWAVInfo(const char *reply, HCRWAVInfo &out);

typedef void (*HCRWAVInfoCallback)(const HCRWAVInfo &info);

class HCRVocalizer
{
public:
    /**
     * @brief Configure the HCRVocalizer for I2C
     * 
     * @param addr the I2C Address in hexidecimal
     * @param i2c the I2C interface (aka "Wire")
     */
    HCRVocalizer(const uint8_t addr, TwoWire &i2c);

    /**
     * @brief Configure the HCRVocalizer for I2C with a baud rate
     * 
     * @param addr the I2C Address in hexidecimal
     * @param i2c the I2C interface (aka "Wire")
     * @param baud the baud rate
     */
    HCRVocalizer(const uint8_t addr, TwoWire &i2c, int baud);
    
    /**
     * @brief Configure the HCRVocalizer for Hardware Serial with a baud rate
     * 
     * @param conn the serial connection
     * @param baud the baud rate
     */
    HCRVocalizer(HardwareSerial *conn,int baud);

    /**
     * @brief Configure the HCRVocalizer for Software Serial with a baud rate
     * 
     * @param conn the serial connection
     * @param baud the baud rate
     */
    HCRVocalizer(SoftwareSerial *conn,int baud);

    /**
     * @brief Configure the HCRVocalizer for Serial with specific rx and tx pins
     * 
     * @param rx the rx pin number
     * @param tx the tx pin number
     * @param baud the baud rate
     */
    HCRVocalizer(int rx, int tx, int baud);

    /**
    * @brief Initializes the vocalizer
    * 
    */
    void begin(void);

    /**
     * @brief Initializes the vocalizer with a refresh speed
     * 
     * @param refspeed
     */
    void begin(const uint16_t refspeed);
    
    /**
     * @brief Forces the vocalizer to update
     * 
     */
    void update(void);

    /**
     * @brief Triggers an audio response of the specific emotion and level
     * 
     * @param e the emotion (HAPPY|SAD|MAD|SCARED)
     * @param v the level (EMOTE_MODERATE|EMOTE_STRONG)
     */
    void Trigger(int e,int v);

    /**
     * @brief Stimulate an audio response of the specific emotion and level
     * 
     * @param e the emotion (HAPPY|SAD|MAD|SCARED)
     * @param v the level (EMOTE_MODERATE|EMOTE_STRONG)
     */
    void Stimulate(int e,int v);

    /**
    * @brief Triggers the Overload response
    * 
    */
    void Overload(void);

    /**
    * @brief Triggers a single muse
    *
    */
    void Muse(void);

    /**
    * @brief Configures muse minimum and maximum duration between
    * emotes
    * 
    * @param min in seconds
    * @param max in seconds
    */
    void Muse(int min, int max);

    /**
    * @brief Stops all wavs playing and any emotes
    * 
    */ 
    void Stop(void);

    /**
    * @brief Stops whatever emote is playing
    * 
    */
    void StopEmote(void);

    /**
     * @brief Overrides normalization of emotional state
     * 1 is enabled, 0 is disabled
     * 
     * @param v int
     */
    void OverrideEmotions(int v);

    /**
     * @brief Resets all emotions back to 0
     * 
     */
    void ResetEmotions(void);

    /**
     * @brief Sets an emotion to a specific value
     * 
     * @param e the emotion type (HAPPY|SAD|MAD|SCARED)
     * @param v the emotion value
     */
    void SetEmotion(int e,int v);

    /**
     * @brief Turn on or off random periodical mumbling audio animation
     * 1 is enabled, 0 is disabled
     * @param v 
     */
    void SetMuse(int v);

    /**
     * @brief Plays a WAV file by file number
     * 
     * @param v the channel (CH_A|CH_B)
     * @param file the file number
     */
    void PlayWAV(int v,int file);

    /**
     * @brief Plays a WAV file by file name
     * 
     * @param v the channel (CH_A|CH_B)
     * @param file the file name prefix (e.g. "0000")
     */
    void PlayWAV(int v,String file);

    /**
     * @brief Stops the WAV playing on the specified channel
     * 
     * @param ch the channel (CH_A|CH_B)
     */
    void StopWAV(int ch);

    /**
     * @brief Stops the WAV playing on the specified channel
     * 
     * @param ch the channel (CH_V|CH_A|CH_B)
     * @param v  the volume level (0-100)
     */
    void SetVolume(int e,int v);

    /**
     * @brief Retrieve the current state of each emotion
     * 
     * @return int* 
     */
    int* GetEmotions(void);

    /**
     * @brief Retrieve the current state of a specified emotion
     * 
     * @param e the emotion (HAPPY|SAD|MAD|SCARED)
     * @return int 
     */
    int GetEmotion(int e);

    /**
     * @brief Gets the length of the current emote duration
     * 
     * @return float 
     */
    float GetDuration(void);

    /**
     * @brief Retrieves the status of whether override is enabled
     * 
     * @return int 
     */
    int GetOverride(void);

    /**
     * @brief Returns value of whether audio is currently playing
     * 
     * @return true 
     * @return false 
     */
    bool IsPlaying(void);

    /**
     * @brief Returns value of whether audio is currently playing on
     * the specified channel
     * 
     * @param ch the audio channel (CH_V|CH_A|CH_B)
     * @return true 
     * @return false 
     */
    bool IsPlaying(int ch);

    /**
     * @brief Retrieves whether muse is currently enabled or disabled
     * 1 is enabled, 0 is disabled
     *
     * @return int 
     */
    int GetMuse(void);

    /**
     * @brief Returns an interger of the number of compatible WAV files
     * detected on the SD Card
     * 
     * @return int 
     */
    int GetWAVCount(void);

    /**
     * @brief Returns the file number of the WAV currently playing on
     * the specified channel or -1 if nothing is playing
     * 
     * @param ch the audio channel (CH_V|CH_A|CH_B)
     * @return int
     */
    int GetPlayingWAV(int ch);

    /**
     * @brief Asks the vocalizer for entry `index` of the SD card's WAV file
     * list (firmware v7 and later; older firmware ignores it). The reply
     * arrives through update(): read it with GetWAVInfo() or have it passed
     * to the callback set with onWAVInfo().
     *
     * Entries are in the card's directory order, not sorted. Valid indexes
     * are 0 to GetWAVCount() - 1; past the end, the reply has exists() false.
     *
     * @param index the list position, 0 to 99999; anything else sends nothing
     */
    void RequestWAVInfo(long index);

    /**
     * @brief The most recent WAV list entry received. Check its index
     * against the one requested, and exists() for the end of the list.
     *
     * @return const HCRWAVInfo&
     */
    const HCRWAVInfo &GetWAVInfo(void);

    /**
     * @brief Call `callback` with each WAV list entry as it arrives, so a
     * sketch can list every file without polling. Pass nullptr to stop.
     *
     * @param callback the function to call
     */
    void onWAVInfo(HCRWAVInfoCallback callback);

    /**
     * @brief Retrieves the volume level of the specified channel
     * 
     * @param e the audio channel (CH_V|CH_A|CH_B)
     * @return float 
     */
    float getVolume(int e);
    void getUpdate(void);

    void dfPlayer();

    /**
     * @brief Route outbound commands through an external transport instead
     * of this vocalizer's configured serial/I2C link. See HCRTransport.
     *
     * @param transport the transport to use; commands are offered to it via
     *        HCRTransport::send() before falling back to the local link
     */
    void setExternalTransport(HCRTransport *transport);

    /**
     * @brief Stop routing through an external transport and resume writing
     * to this vocalizer's configured serial/I2C link.
     */
    void clearExternalTransport(void);

private:
    uint8_t _i2caddr=0;
    TwoWire *_i2c;
    HardwareSerial *_serial;
    SoftwareSerial *_softserial;
    int _serialBaud;
    int connectionType;
    HCRTransport *_externalTransport = nullptr;
    HCRWAVInfo _wavInfo;
    HCRWAVInfoCallback _wavInfoCallback = nullptr;

    void transmit(String command);
    void transmit(String command, bool retry);
    void receive(void);
    void sendCommand(String command);
    void receiveData(char ch);
    void receiveData(String data);
    void processCommands(char* input);
    String getValue(String data, char separator, int index);

protected:
    char hcrstartMarker = '<';
    char hcrendMarker = '>';
    char cmdBuffer[HCR_BUFFER_SIZE];
    unsigned cmdPos = 0;
    byte connection;
    int refreshSpeed;
    int emote_happy;
    int emote_sad;
    int emote_mad;
    int emote_scared;
    int state_override;
    int state_musing;
    int state_files;
    float state_duration;
    int state_chv;
    int state_cha;
    int state_chb;
    int Volume_V;
    int Volume_A;
    int Volume_B;
};

using namespace std;
//ToString
inline String ToString (double d)
{
	char buffer[32];
	snprintf(buffer, sizeof(buffer), "%g", d);
	return buffer;
}
inline String ToString (float d)
{
	char buffer[16];
	snprintf(buffer, sizeof(buffer), "%g", d);
	return buffer;
}
inline String ToString (char a)
{
	return String(a).c_str();
}
inline String ToString (const char* a)
{
	return String(a).c_str();
}
inline String ToString (int number)
{
	return String(number).c_str();
}
inline String ToString (int number, String thing)
{
	String Prefix = "";
	if (thing == "00")
	{
		if (number <= 9)
		{
			Prefix = "0";	
		}
	}
	return (Prefix + String(number)).c_str();
}
inline String ToString (bool d)
{
	if (d)
	{
		return "true";	
	}
	return "false";
}

#endif