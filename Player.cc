/******************************************************************************
*
* NOT GARY'S AUDIO PLAYER, MAC EDITION
*
* WRITTEN BY NOT GARY (GREGORY F MARTIN)
*
* PLAYS AN AUDIO FILE, WHEN INVOKED, AND WILL RUN UNTIL EITHER THE AUDIO FILE
* PLAYS TO THE END OR A STOP REQUEST IS MADE. AT WHICH POINT, THE PROGRAM WILL
* TERMINATE. THIS IS REALLY, SERIOUSLY, NOT THE MOST EFFICIENT WAY TO DO THIS,
* AND I'LL LIKELY REFACTOR IT IN THE NEAR FUTURE, BUT FOR A QUICK ONE-SHOT USE
* IN DEMO SCENE SHIT, ESPECIALLY MINE, IT'LL WORK.
*
* THE CURRENTLY PLAYING AUDIO FILE CAN BE CONTROLLED BY FEEDING THE PROGRAM
* SPECIFIC CHARACTERS WHILE IT'S RUNNING. THE INTERFACE CAN BE GLEANED BY
* EITHER READING THE MAIN FUNCTION OR BY INVOKING WITH -H TO GET THE HELP
* OUTPUT. AS STATED ABOVE, IF THE S KEY IS FED TO STOP THE AUDIO, THE PROGRAM
* WILL STOP THE AUDIO AND TERMINATE.
*
* THIS CODE IS USING SOME OLDER-STYLE OPENAL CODE THAT WILL PUKE A SHIT TON OF
* WARNINGS FROM CLANG. I DON'T REALLY CARE ABOUT THAT RIGHT NOW AS NONE OF THE
* SYMBOLS HAVE BEEN EXPLICITLY DEPRECATED, BUT I'LL REFINE IT IN A LATER
* REVISION.
*
******************************************************************************/

#include <iostream>
#include <vector>
#include <fstream>
#include <cstring>
#include <string>
#include <cmath>

// UNIX HEADERS FOR NON-BLOCKING AND INPUT CHECKING
#include <unistd.h>
#include <sys/select.h>

// MACOS OPENAL FRAMEWORK
#include <OpenAL/al.h>
#include <OpenAL/alc.h>

const std::string HELP_NOT_GARY_TITLE_L1_LIT = R"( __   __     ______     ______      ______     ______     ______     __  __)";
const std::string HELP_NOT_GARY_TITLE_L2_LIT = R"(/\ "-.\ \   /\  __ \   /\__  _\    /\  ___\   /\  __ \   /\  == \   /\ \_\ \)";
const std::string HELP_NOT_GARY_TITLE_L3_LIT = R"(\ \ \-.  \  \ \ \/\ \  \/_/\ \/    \ \ \__ \  \ \  __ \  \ \  __<   \ \____ \)";
const std::string HELP_NOT_GARY_TITLE_L4_LIT = R"( \ \_\\"\_\  \ \_____\    \ \_\     \ \_____\  \ \_\ \_\  \ \_\ \_\  \/\_____\)";
const std::string HELP_NOT_GARY_TITLE_L5_LIT = R"(  \/_/ \/_/   \/_____/     \/_/      \/_____/   \/_/\/_/   \/_/ /_/   \/_____/)";
const std::string HELP_NOT_GARY_TITLE_L1_ACT = "\x1B[38;2;211;4;93m" + HELP_NOT_GARY_TITLE_L1_LIT + "\x1B[m\n";
const std::string HELP_NOT_GARY_TITLE_L2_ACT = "\x1B[38;2;205;46;150m" + HELP_NOT_GARY_TITLE_L2_LIT + "\x1B[m\n";
const std::string HELP_NOT_GARY_TITLE_L3_ACT = "\x1B[38;2;176;85;200m" + HELP_NOT_GARY_TITLE_L3_LIT + "\x1B[m\n";
const std::string HELP_NOT_GARY_TITLE_L4_ACT = "\x1B[38;2;124;117;233m" + HELP_NOT_GARY_TITLE_L4_LIT + "\x1B[m\n";
const std::string HELP_NOT_GARY_TITLE_L5_ACT = "\x1B[38;2;12;142;244m" + HELP_NOT_GARY_TITLE_L5_LIT + "\x1B[m\n\n\n";
const std::string HELP_SUBTITLE = "\t\t\t\tPresents\n";

const std::string HELP_PROGRAM_TITLE_L1_ACT = "\t\t\t\x1B[38;2;4;211;112m╔═╗\x1B[m┬ ┬┌┬┐┬┌─┐  \x1B[38;2;244;193;12m╔═╗\x1B[m┬  ┌─┐┬ ┬┌─┐┬─┐\n";
const std::string HELP_PROGRAM_TITLE_L2_ACT = "\t\t\t\x1B[38;2;4;211;112m╠═╣\x1B[m│ │ ││││ │  \x1B[38;2;244;193;12m╠═╝\x1B[m│  ├─┤└┬┘├┤ ├┬┘\n";
const std::string HELP_PROGRAM_TITLE_L3_ACT = "\t\t\t\x1B[38;2;4;211;112m╩ ╩\x1B[m└─┘─┴┘┴└─┘  \x1B[38;2;244;193;12m╩  \x1B[m┴─┘┴ ┴ ┴ └─┘┴└─\n";

const std::string HELP_MAC_EDITION_TITLE = R"(
.  .        .--  . . . .
|\/|.-. .-  |- .-| .-|-..-..-.
'  '`-`-`-  '--`-'-' '-'`-'' '
)";

/******************************************************************************
*
* LOAD A WAV FILE IN WITHOUT SAYING ANYTHING... ;)
*
******************************************************************************/
bool loadWAV(const std::string& filename, std::vector<char>& buffer, ALenum& format, ALsizei& freq) {
    std::ifstream file(filename, std::ios::binary);
    if(!file.is_open()) {
        return false;
    }

    char chunkId[5] = "\0";
    file.read(chunkId, 4);
    if(std::strcmp(chunkId, "RIFF") != 0) {
        return false;
    }
    
    file.seekg(4, std::ios::cur); 
    file.read(chunkId, 4);
    if(std::strcmp(chunkId, "WAVE") != 0) {
        return false;
    }

    int16_t channels = 0;
    int16_t bitsPerSample = 0;

    while(file.good()) {
        file.read(chunkId, 4);
        int32_t chunkSize = 0;
        file.read(reinterpret_cast<char*>(&chunkSize), 4);

        if(std::strcmp(chunkId, "fmt ") == 0) {
            int16_t audioFormat = 0;
            file.read(reinterpret_cast<char*>(&audioFormat), 2);
            file.read(reinterpret_cast<char*>(&channels), 2);
            file.read(reinterpret_cast<char*>(&freq), 4);
            file.seekg(6, std::ios::cur); 
            file.read(reinterpret_cast<char*>(&bitsPerSample), 2);
            
            int bytesRead = 16;
            if(chunkSize > bytesRead) {
                file.seekg(chunkSize - bytesRead, std::ios::cur);
            }
        } else if(std::strcmp(chunkId, "data") == 0) {
            buffer.resize(chunkSize);
            file.read(buffer.data(), chunkSize);
            break;
        } else {
            file.seekg(chunkSize, std::ios::cur);
        }
    }

    if(channels == 1 && bitsPerSample == 8) {
        format = AL_FORMAT_MONO8;
    } else if(channels == 1 && bitsPerSample == 16) {
        format = AL_FORMAT_MONO16;
    } else if(channels == 2 && bitsPerSample == 8) {
        format = AL_FORMAT_STEREO8;
    } else if(channels == 2 && bitsPerSample == 16) {
        format = AL_FORMAT_STEREO16;
    } else {
        return false;
    }

    return true;
}

/******************************************************************************
*
* AUDIO PLAYER CLASS
*
* ...
*
* PLAYS AUDIO.
*
******************************************************************************/
class AudioPlayer {
public:
    ALuint bufferID;
    ALuint sourceID;
    float durationInSeconds;
    bool isLooping;

    AudioPlayer() : bufferID(0), sourceID(0), durationInSeconds(0.0f), isLooping(false) {
        alGenSources(1, &sourceID);
        alGenBuffers(1, &bufferID);
    }

    ~AudioPlayer() {
        alDeleteSources(1, &sourceID);
        alDeleteBuffers(1, &bufferID);
    }

    bool loadFile(const std::string& filename) {
        stop();
        alSourcei(sourceID, AL_BUFFER, 0);

        std::vector<char> audioData;
        ALenum format;
        ALsizei freq;

        if(!loadWAV(filename, audioData, format, freq)) {
            return false;
        }

        alBufferData(bufferID, format, audioData.data(), static_cast<ALsizei>(audioData.size()), freq);
        alSourcei(sourceID, AL_BUFFER, bufferID);

        int bytesPerSample = 1;
        int channels = 1;

        if(format == AL_FORMAT_MONO16 || format == AL_FORMAT_STEREO16) {
            bytesPerSample = 2;
        }
        if(format == AL_FORMAT_STEREO8 || format == AL_FORMAT_STEREO16) {
            channels = 2;
        }

        durationInSeconds = (float)audioData.size() / (freq * channels * bytesPerSample);

        return true;
    }

    void play() { alSourcePlay(sourceID); }
    void pause() { alSourcePause(sourceID); }
    
    void stop() { 
        // SETS STATE TO AL_STOPPED
        alSourceStop(sourceID); 
    }

    void toggleLooping() {
        isLooping = !isLooping;
        alSourcei(sourceID, AL_LOOPING, isLooping ? AL_TRUE : AL_FALSE);
    }
    
    void setVolume(float volume) {
        if(volume < 0.0f) {
            volume = 0.0f;
        }
        if(volume > 1.0f) {
            volume = 1.0f;
        }
        alSourcef(sourceID, AL_GAIN, volume);
    }

    void seekTo(float seconds) {
        if(seconds < 0.0f) {
            seconds = 0.0f;
        }
        if(seconds > durationInSeconds) {
            seconds = durationInSeconds;
        }
        alSourcef(sourceID, AL_SEC_OFFSET, seconds);
    }
    
    ALint getState() const {
        ALint state;
        alGetSourcei(sourceID, AL_SOURCE_STATE, &state);

        return state;
    }
};

/******************************************************************************
*
* CHECK FOR NON-BLOCKING INPUT
*
******************************************************************************/
bool isInputAvailable() {
    struct timeval tv;
    fd_set fds;
    tv.tv_sec = 0;
    tv.tv_usec = 0; 
    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);
    select(STDIN_FILENO + 1, &fds, nullptr, nullptr, &tv);

    return FD_ISSET(STDIN_FILENO, &fds);
}

/******************************************************************************
*
* MAYNE METHOD!
*
******************************************************************************/
int main(int argc, char* argv[]) {
    if(argc > 1 && std::string(argv[1]) == "-h") {
        // std::cout << "Not Gary's Audio Player (Mac Edition)\n";
        std::cout << HELP_NOT_GARY_TITLE_L1_ACT <<
            HELP_NOT_GARY_TITLE_L2_ACT <<
            HELP_NOT_GARY_TITLE_L3_ACT <<
            HELP_NOT_GARY_TITLE_L4_ACT <<
            HELP_NOT_GARY_TITLE_L5_ACT << 
            HELP_SUBTITLE << std::endl;
        std::cout << HELP_PROGRAM_TITLE_L1_ACT <<
            HELP_PROGRAM_TITLE_L2_ACT <<
            HELP_PROGRAM_TITLE_L3_ACT << std::endl;
        std::cout << "\t\t" << HELP_MAC_EDITION_TITLE << std::endl;
        std::cout << "Plays an audio file in the background using OpenAL.\n";
        std::cout << "This version was compiled specifically to work on Mac. It will likely NOT WORK on other OSes!\n";
        std::cout << "Direct invocation is meant only to test functionality. This program is intended to be called from a dedicated PowerShell Runspace.\n\n";
        std::cout << "Another caveat: this program only works with WAV files.\n\n";
        std::cout << "Usage: " << argv[0] << " <path_to_wav_file>\n\n";
        std::cout << "Controls during playback:\n";
        std::cout << "  [p] Play\n";
        std::cout << "  [h] Pause\n";
        std::cout << "  [s] Stop (Exits)\n";
        std::cout << "  [l] Toggle Loop\n";
        std::cout << "  [r] Rewind\n";
        std::cout << "  [+] Volume Up\n";
        std::cout << "  [-] Volume Down\n";
        std::cout << "  [q] Quit\n";

        return 0;
    }

    // SILENTLY FAIL IF INVOCATION IS BAD
    if(argc < 2) {
        return 1; 
    }

    ALCdevice* device = alcOpenDevice(nullptr);
    if(!device) {
        return 1;
    }
    ALCcontext* context = alcCreateContext(device, nullptr);
    alcMakeContextCurrent(context);

    AudioPlayer player;
    
    if(!player.loadFile(argv[1])) {
        alcMakeContextCurrent(nullptr);
        alcDestroyContext(context);
        alcCloseDevice(device);

        return 1;
    }

    // AUTO START THE SONG
    player.play();
    
    bool running = true;
    float currentVolume = 1.0f;
    
    while(running) {
        // CHECK FOR THE END OF THE TRACK
        if(player.getState() == AL_STOPPED) {
            running = false;
        }

        // CHECK FOR INPUT
        if(isInputAvailable()) {
            char input;
            std::cin >> input;

            switch(input) {
                case 'p': player.play(); break;
                case 'h': player.pause(); break;
                case 's': 
                    player.stop(); 
                    running = false; // EXPLICIT STOP TRIGGERS EXIT
                    break;
                case 'r': player.seekTo(0.0f); break;
                case 'l': player.toggleLooping(); break;
                case '+': 
                    currentVolume += 0.1f; 
                    if(currentVolume > 1.0f) {
                        currentVolume = 1.0f;
                    }
                    player.setVolume(currentVolume);
                    break;
                case '-': 
                    currentVolume -= 0.1f; 
                    if(currentVolume < 0.0f) {
                        currentVolume = 0.0f;
                    }
                    player.setVolume(currentVolume);
                    break;
                case 'q': running = false; break;
                default:
                    if(isdigit(input) && input != '0') {
                        float percentage = (input - '0') / 10.0f;
                        player.seekTo(player.durationInSeconds * percentage);
                    }
                    break;
            }
        }

        usleep(50000); // SMALL 50MS DELAY
    }

    alcMakeContextCurrent(nullptr);
    alcDestroyContext(context);
    alcCloseDevice(device);

    return 0;
}

