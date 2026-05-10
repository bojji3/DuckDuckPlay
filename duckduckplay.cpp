/*
 * ============================================================
 *   C++ Music Player - SFML Edition
 *
 *   Features:
 *   1. Browse songs with UP/DOWN arrow keys
 *   2. LEFT/RIGHT arrow keys seek -10 or +10 seconds
 *   3. Pause, Stop, Next, Previous, Random
 *   4. Shuffle (keeps current song at the top)
 *   5. Custom Playlist (add/remove songs with [P])
 *   6. Search and Sort
 *   7. KTV / Lyrics Mode (add more songs easily - see below)
 *   8. Play history / Wrapped summary
 *   9. Add and Delete songs
 * ============================================================
 *
 *  HOW TO COMPILE (Windows + MinGW):
 *    g++ duckduckplay.cpp -o duckduckplay.exe
 *        -I<sfml_folder>/include
 *        -L<sfml_folder>/lib
 *        -lsfml-audio -lsfml-system
 *
 *  FILES NEEDED (same folder as the .exe):
 *    playlist.csv              -- your song library (auto-created)
 *    history.csv               -- auto-created when songs are played
 *    shape_of_my_heart.csv     -- lyrics for KTV mode
 *    sfml-audio-2.dll, sfml-system-2.dll, openal32.dll
 *
 *  HOW TO ADD MORE KTV SONGS:
 *    1. Create a CSV file for the lyrics (e.g., alipin.csv)
 *       Format of each row:  Verse text, Start time (MM:SS), End time (MM:SS or END)
 *       Example row:  Ikaw ang aking alipin,0:30,0:45
 *    2. Scroll down to the KTV LIBRARY section and add a line there.
 */

#include <SFML/Audio.hpp>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cstdlib>
#include <ctime>
#include <vector>
#include <map>
#include <windows.h>
#include <conio.h>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

using namespace std;

//  CONSTANTS  (change these if you need to)

const string CSV_FILE        = "data/playlist.csv";
const string HISTORY_FILE    = "data/history.csv";
const string EXPECTED_HEADER = "Title,Artist,Album,Genre,Year,Duration,FilePath";
const string HISTORY_HEADER  = "Title,Artist,Genre,Timestamp";
const int    MAX_SONGS       = 500;
const int    MAX_FIELDS      = 7;
const int    VIEWPORT_SIZE   = 10;   // how many songs are visible at once
const int    SCREEN_WIDTH    = 70;   // width of the display in characters

//  ANSI COLOR CODES

const string RST  = "\033[0m";
const string BOLD = "\033[1m";
const string DIM  = "\033[2m";
const string RED  = "\033[31m";
const string GRN  = "\033[32m";
const string YEL  = "\033[33m";
const string BLU  = "\033[34m";
const string MAG  = "\033[35m";
const string CYN  = "\033[36m";
const string WHT  = "\033[37m";
const string BRED = "\033[91m";
const string BGRN = "\033[92m";
const string BYEL = "\033[93m";
const string BBLU = "\033[94m";
const string BMAG = "\033[95m";
const string BCYN = "\033[96m";
const string BWHT = "\033[97m";

void enableAnsi() {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    GetConsoleMode(hOut, &mode);
    SetConsoleMode(hOut, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
}

//  KTV LIBRARY
//
//  To add a new KTV song:
//    1. Create a CSV file for the lyrics (e.g., alipin.csv)
//    2. Add a new line below in the ktvLibrary array like this:
//         { "Alipin", "alipin.csv" },
//    3. Make sure the song title matches what is in your playlist.
//
//  Lyrics CSV format (each row):
//    Verse text, Start time (MM:SS), End time (MM:SS or END)

struct KtvEntry {
    string songTitle;   // must match the title in your playlist
    string csvFile;     // filename of the lyrics CSV
};

KtvEntry ktvLibrary[] = {
    { "Alipin", "lyrics/alipin.csv" },
    { "Breakin' My Heart", "lyrics/breakin_my_heart.csv" },
    { "Human Nature", "lyrics/human_nature.csv" },
    { "Incomplete", "lyrics/incomplete.csv" },
    { "Knocks Me Off My Feet", "lyrics/knocks_me_off_my_feet.csv" },
    { "Lead Me Lord", "lyrics/lead_me_lord.csv" },
    { "Lifetime", "lyrics/lifetime.csv" },
    { "Never Gonna Give You Up", "lyrics/never_gonna_give_you_up.csv" },
    { "On Bended Knee", "lyrics/on_bended_knee.csv" },
    { "Rude", "lyrics/rude.csv" },
    { "Shape of My Heart", "lyrics/shape_of_my_heart.csv" },
    { "Wannabe", "lyrics/wannabe.csv" }
};

// This automatically counts how many KTV songs are defined above
const int KTV_COUNT = sizeof(ktvLibrary) / sizeof(ktvLibrary[0]);

//  UTILITY FUNCTIONS

void clearScreen() {
    system("cls");
}

void sleepMs(int ms) {
    Sleep(ms);
}

// Move the cursor back to the top-left corner of the console
void moveCursorHome() {
    HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    COORD  pos    = {0, 0};
    SetConsoleCursorPosition(handle, pos);
}

// Erase everything from the cursor to the end of the current line
void clearRestOfLine() {
    HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (GetConsoleScreenBufferInfo(handle, &info)) {
        COORD currentPos   = info.dwCursorPosition;
        DWORD charsToErase = info.dwSize.X - currentPos.X;
        DWORD charsWritten;
        FillConsoleOutputCharacterA(handle, ' ', charsToErase, currentPos, &charsWritten);
        SetConsoleCursorPosition(handle, currentPos);
    }
}

// Show or hide the blinking text cursor
void showCursor(bool visible) {
    HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO cursorInfo;
    GetConsoleCursorInfo(handle, &cursorInfo);
    cursorInfo.bVisible = visible ? TRUE : FALSE;
    SetConsoleCursorInfo(handle, &cursorInfo);
}

// If the string is too long, cut it short and add "..."
string truncate(const string& text, int maxLength) {
    if ((int)text.size() <= maxLength) return text;
    return text.substr(0, maxLength - 3) + "...";
}

// Convert all letters in a string to lowercase
string toLower(string text) {
    for (int i = 0; i < (int)text.size(); i++) {
        text[i] = (char)tolower(text[i]);
    }
    return text;
}

// Remove spaces, tabs, and carriage returns from the start and end
string trim(string text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\r' || text.front() == '\t')) {
        text.erase(text.begin());
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\r' || text.back() == '\t')) {
        text.pop_back();
    }
    return text;
}

//  SONG  --  holds all information about one song

class Song {
public:
    string title;
    string artist;
    string album;
    string genre;
    string duration;   // stored as "MM:SS" (e.g., "3:45")
    string filePath;
    int    year;
    int    playCount;  // how many times this song has been played this session

    Song() : year(0), playCount(0) {}

    Song(string t, string ar, string al, string g, int y, string d, string fp)
        : title(t), artist(ar), album(al), genre(g), year(y),
          duration(d), filePath(fp), playCount(0) {}

    // Convert the "MM:SS" duration string into a total number of seconds
    int durationSeconds() const {
        size_t colonPos = duration.find(':');
        if (colonPos == string::npos) return 0;
        int minutes = stoi(duration.substr(0, colonPos));
        int seconds = stoi(duration.substr(colonPos + 1));
        return minutes * 60 + seconds;
    }
};

//  NODE  --  one element in the doubly-linked circular list

class Node {
public:
    Song  song;
    Node* next;   // points to the song after this one
    Node* prev;   // points to the song before this one

    Node(Song s) : song(s), next(nullptr), prev(nullptr) {}
};

//  LYRIC LINE  --  one line of lyrics with its timing

struct LyricLine {
    string verse;      // the lyric text
    int    startSec;   // when this lyric appears (in seconds from start)
    int    endSec;     // when it disappears (-1 means "until the song ends")
};

//  PLAYLIST  --  a named collection of songs identified by "title|artist" keys

struct Playlist {
    string name;
    vector<string> songKeys;
};

//  HISTORY MANAGER  --  saves and displays your play history

class HistoryManager {
public:
    // Write one song to the history file with the current date and time
    void record(const Song& s) {
        // Get the current date and time as a string
        time_t now = time(nullptr);
        char   timeBuffer[32];
        strftime(timeBuffer, sizeof(timeBuffer), "%Y-%m-%d %H:%M:%S", localtime(&now));

        // Check if the history file already has a header row
        ifstream checkFile(HISTORY_FILE);
        bool hasHeader = false;
        if (checkFile.is_open()) {
            string firstLine;
            getline(checkFile, firstLine);
            if (firstLine.find("Title") != string::npos) hasHeader = true;
            checkFile.close();
        }

        // Open the file in append mode so we don't erase old entries
        ofstream outFile(HISTORY_FILE, ios::app);
        if (!outFile.is_open()) return;
        if (!hasHeader) outFile << HISTORY_HEADER << "\n";
        outFile << s.title  << ","
                << s.artist << ","
                << s.genre  << ","
                << timeBuffer << "\n";
        outFile.close();
    }

    // Read the history file and show a "Wrapped" summary
    void showWrapped() {
        ifstream inFile(HISTORY_FILE);
        if (!inFile.is_open()) {
            cout << "\n  No play history found yet.\n";
            return;
        }

        // Count how many times each song, artist, and genre was played
        map<string, int> songCount;
        map<string, int> artistCount;
        map<string, int> genreCount;

        string line;
        getline(inFile, line); // skip the header row
        int totalPlays = 0;

        while (getline(inFile, line)) {
            if (line.empty()) continue;

            // Split the line by commas: Title, Artist, Genre, Timestamp
            vector<string> fields;
            stringstream   ss(line);
            string         token;
            while (getline(ss, token, ',')) {
                fields.push_back(trim(token));
            }
            if (fields.size() < 3) continue;

            songCount[fields[0]]++;
            artistCount[fields[1]]++;
            genreCount[fields[2]]++;
            totalPlays++;
        }
        inFile.close();

        if (totalPlays == 0) {
            cout << "\n  No plays recorded yet.\n";
            return;
        }

        // Find the most-played song, artist, and genre
        string topSong = "", topArtist = "", topGenre = "";
        int    topSongCount = 0, topArtistCount = 0, topGenreCount = 0;

        for (auto& entry : songCount) {
            if (entry.second > topSongCount) {
                topSong      = entry.first;
                topSongCount = entry.second;
            }
        }
        for (auto& entry : artistCount) {
            if (entry.second > topArtistCount) {
                topArtist      = entry.first;
                topArtistCount = entry.second;
            }
        }
        for (auto& entry : genreCount) {
            if (entry.second > topGenreCount) {
                topGenre      = entry.first;
                topGenreCount = entry.second;
            }
        }

        clearScreen();
        string rule(SCREEN_WIDTH, '=');
        cout << CYN << rule << RST << "\n";
        cout << "         " << BOLD + YEL + "*** YOUR SPOTIFY-WRAPPED SUMMARY ***" + RST << "\n";
        cout << CYN << rule << RST << "\n\n";
        cout << "  Total plays recorded : " << totalPlays    << "\n\n";
        cout << "  Most Played Song     : \"" << topSong     << "\" (" << topSongCount   << " plays)\n";
        cout << "  Favorite Artist      : "   << topArtist   << "  (" << topArtistCount << " plays)\n";
        cout << "  Top Genre            : "   << topGenre    << "  (" << topGenreCount  << " plays)\n\n";

        // List all songs sorted by play count (most played first)
        // Using bubble sort so the logic is easy to follow
        vector<pair<string, int>> sorted(songCount.begin(), songCount.end());
        for (int i = 0; i < (int)sorted.size() - 1; i++) {
            for (int j = 0; j < (int)sorted.size() - 1 - i; j++) {
                if (sorted[j].second < sorted[j + 1].second) {
                    swap(sorted[j], sorted[j + 1]);
                }
            }
        }

        cout << "  -- All Song Plays --\n";
        for (int i = 0; i < (int)sorted.size(); i++) {
            cout << "    " << sorted[i].second << "x  " << sorted[i].first << "\n";
        }

        cout << "\n" << CYN << rule << RST << "\n";
        cout << "\n  " << DIM << "Press Enter to return..." << RST;
        showCursor(true);
        cin.get();
        showCursor(false);
    }
};

//  LYRICS ENGINE  --  loads lyrics from a CSV and looks them up

class LyricsEngine {
    vector<LyricLine> lines;

    // Convert "MM:SS" to seconds, or return -1 for the word "END"
    int parseTime(const string& timeText) {
        if (timeText == "END" || timeText == "end") return -1;
        size_t colonPos = timeText.find(':');
        if (colonPos == string::npos) return 0;
        int minutes = stoi(timeText.substr(0, colonPos));
        int seconds = stoi(timeText.substr(colonPos + 1));
        return minutes * 60 + seconds;
    }

public:
    // Load lyrics from a CSV file.
    // Each row in the CSV should be:  Verse text, Start time, End time
    // Returns true if the file was loaded successfully.
    bool load(const string& filePath) {
        lines.clear();
        ifstream inFile(filePath);
        if (!inFile.is_open()) return false;

        string line;
        getline(inFile, line); // skip the header row

        while (getline(inFile, line)) {
            if (line.empty()) continue;

            // Split the line by commas into: verse, startTime, endTime
            vector<string> fields;
            stringstream   ss(line);
            string         token;
            while (getline(ss, token, ',')) {
                fields.push_back(trim(token));
            }
            if (fields.size() < 3) continue;

            LyricLine lyricLine;
            lyricLine.verse    = fields[0];
            lyricLine.startSec = parseTime(fields[1]);
            lyricLine.endSec   = parseTime(fields[2]);
            lines.push_back(lyricLine);
        }
        return !lines.empty();
    }

    // Return the lyric text that should be shown at 'elapsedSeconds'
    string getLine(int elapsedSeconds) const {
        for (int i = 0; i < (int)lines.size(); i++) {
            // -1 in endSec means "goes until the very end of the song"
            int endTime = (lines[i].endSec == -1) ? 99999 : lines[i].endSec;
            if (elapsedSeconds >= lines[i].startSec && elapsedSeconds < endTime) {
                return lines[i].verse;
            }
        }
        return ""; // no lyric at this moment (instrumental part)
    }

    bool loaded() const { return !lines.empty(); }
};

//  AUDIO ENGINE  --  wraps SFML music playback controls

class AudioEngine {
    sf::Music music;
    string    loadedPath; // the file path of the currently loaded song

public:
    // Load an audio file. Returns true on success.
    bool load(const string& path) {
        // No need to reload if it's already loaded and still playing
        if (loadedPath == path && music.getStatus() != sf::SoundSource::Stopped) {
            return true;
        }
        music.stop();
        if (!music.openFromFile(path)) {
            cout << "  [!] Cannot open audio file: " << path << "\n";
            return false;
        }
        loadedPath = path;
        return true;
    }

    void play()   { music.play();  }
    void pause()  { music.pause(); }
    void resume() { music.play();  }

    void stop() {
        music.stop();
        loadedPath = "";
    }

    // Jump to a specific position in the song (newSeconds from the start)
    void seek(int newSeconds) {
        if (newSeconds < 0) newSeconds = 0;
        music.setPlayingOffset(sf::seconds((float)newSeconds));
    }

    bool isPlaying() const { return music.getStatus() == sf::SoundSource::Playing; }
    bool isPaused()  const { return music.getStatus() == sf::SoundSource::Paused;  }
    bool isStopped() const { return music.getStatus() == sf::SoundSource::Stopped; }

    // How many seconds have elapsed since the song started playing
    int elapsedSeconds() const {
        return (int)music.getPlayingOffset().asSeconds();
    }
};

//  CSV MANAGER  --  reads and writes playlist.csv

class CSVManager {
public:
    // Split one CSV line into exactly 'fieldCount' fields.
    // Returns false if the number of fields doesn't match.
    bool parseLine(string line, string fields[], int fieldCount) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        int    fieldIndex = 0;
        string token      = "";
        for (int i = 0; i <= (int)line.size(); i++) {
            if (i == (int)line.size() || line[i] == ',') {
                if (fieldIndex >= fieldCount) return false;
                fields[fieldIndex] = token;
                fieldIndex++;
                token = "";
            } else {
                token += line[i];
            }
        }
        return fieldIndex == fieldCount;
    }

    // Check if a song with this title and artist already exists in the file
    bool isDuplicate(const string& title, const string& artist) {
        ifstream inFile(CSV_FILE);
        if (!inFile.is_open()) return false;
        string line;
        getline(inFile, line); // skip header
        while (getline(inFile, line)) {
            if (line.empty()) continue;
            string fields[MAX_FIELDS];
            if (!parseLine(line, fields, MAX_FIELDS)) continue;
            if (toLower(fields[0]) == toLower(title) &&
                toLower(fields[1]) == toLower(artist)) {
                inFile.close();
                return true;
            }
        }
        inFile.close();
        return false;
    }

    // Append one song to the end of the CSV file
    void saveSong(const Song& s) {
        // Create the file with a header if it doesn't have one yet
        ifstream checkFile(CSV_FILE);
        bool hasHeader = false;
        if (checkFile.is_open()) {
            string firstLine;
            getline(checkFile, firstLine);
            if (firstLine.find("Title") != string::npos) hasHeader = true;
            checkFile.close();
        }
        if (!hasHeader) {
            ofstream headerFile(CSV_FILE);
            headerFile << EXPECTED_HEADER << "\n";
            headerFile.close();
        }

        // Ensure the file ends with a newline before appending.
        // If it doesn't (e.g. edited externally), the new song would be
        // glued onto the last line, so we write the missing newline first.
        {
            ifstream peekFile(CSV_FILE, ios::ate | ios::binary);
            if (peekFile.is_open() && peekFile.tellg() > 0) {
                peekFile.seekg(-1, ios::end);
                char lastChar = '\0';
                peekFile.get(lastChar);
                peekFile.close();
                if (lastChar != '\n') {
                    ofstream fixFile(CSV_FILE, ios::app | ios::binary);
                    fixFile << "\n";
                    fixFile.close();
                }
            }
        }

        ofstream outFile(CSV_FILE, ios::app);
        if (!outFile.is_open()) return;
        outFile << s.title    << "," << s.artist   << "," << s.album << ","
                << s.genre    << "," << s.year      << "," << s.duration << ","
                << s.filePath << "\n";
        outFile.close();
    }

    // Load all songs from the CSV file into the given array.
    // Returns how many songs were loaded.
    int loadSongs(Song songs[], int maxSongs) {
        ifstream inFile(CSV_FILE);
        if (!inFile.is_open()) return 0;
        string line;
        getline(inFile, line); // skip header
        int count = 0;
        while (getline(inFile, line) && count < maxSongs) {
            if (line.empty()) continue;
            string fields[MAX_FIELDS];
            if (!parseLine(line, fields, MAX_FIELDS)) continue;
            try {
                songs[count] = Song(fields[0], fields[1], fields[2], fields[3],
                                    stoi(fields[4]), fields[5], fields[6]);
                count++;
            } catch (...) {}
        }
        inFile.close();
        return count;
    }

    // Rewrite the entire CSV from scratch (used after deleting a song)
    void rewriteAll(Node* head) {
        if (!head) {
            ofstream outFile(CSV_FILE);
            outFile << EXPECTED_HEADER << "\n";
            outFile.close();
            return;
        }
        ofstream outFile(CSV_FILE);
        if (!outFile.is_open()) return;
        outFile << EXPECTED_HEADER << "\n";
        Node* current = head;
        do {
            Song& s = current->song;
            outFile << s.title    << "," << s.artist   << "," << s.album << ","
                    << s.genre    << "," << s.year      << "," << s.duration << ","
                    << s.filePath << "\n";
            current = current->next;
        } while (current != head);
        outFile.close();
    }

    // Create the CSV file with just a header if it doesn't exist yet
    void ensureCSV() {
        ifstream checkFile(CSV_FILE);
        if (checkFile.is_open()) {
            string firstLine;
            getline(checkFile, firstLine);
            checkFile.close();
            if (trim(firstLine) == EXPECTED_HEADER) return;
        }
        ofstream outFile(CSV_FILE);
        outFile << EXPECTED_HEADER << "\n";
        outFile.close();
    }
};

//  MUSIC PLAYER  --  the main class that ties everything together

class MusicPlayer {
    Node* head;           // first node in the circular linked list
    Node* current;        // the node that is currently playing
    Node* browseCursor;   // the node that is currently highlighted
    bool  paused;
    bool  firstDraw;      // when true, do a full clear before drawing

    AudioEngine    audio;
    CSVManager     csv;
    HistoryManager history;

    // Playlists: multiple named collections of "title|artist" keys
    vector<Playlist> playlists;
    int playlistBrowseIdx = 0; // which song is highlighted when inside a playlist



    //  LINKED LIST HELPERS


    // Build a unique identifier string for a song
    string makeKey(const Song& s) {
        return s.title + "|" + s.artist;
    }

    // Count how many nodes are in the circular list
    int countSongs() const {
        if (!head) return 0;
        int   count = 0;
        Node* node  = head;
        do {
            count++;
            node = node->next;
        } while (node != head);
        return count;
    }

    // Add a new song at the end of the circular list
    void insertAtEnd(Song s) {
        Node* newNode = new Node(s);
        if (!head) {
            // First node: points to itself in both directions
            newNode->next = newNode;
            newNode->prev = newNode;
            head = newNode;
            return;
        }
        // Insert between the tail and head
        Node* tail    = head->prev;
        tail->next    = newNode;
        newNode->prev = tail;
        newNode->next = head;
        head->prev    = newNode;
    }

    // Remove a node and return the node that came after it
    Node* removeNode(Node* nodeToRemove) {
        if (!nodeToRemove) return nullptr;
        if (countSongs() == 1) {
            // Only one node in the list - list becomes empty
            delete nodeToRemove;
            head = nullptr;
            return nullptr;
        }
        Node* nextNode = nodeToRemove->next;
        nodeToRemove->prev->next = nodeToRemove->next;
        nodeToRemove->next->prev = nodeToRemove->prev;
        if (head == nodeToRemove) head = nextNode;
        delete nodeToRemove;
        return nextNode;
    }

    // Shuffle all songs using the Fisher-Yates algorithm.
    // If a song is currently playing, it is moved to position 1 (the head)
    // so the user can still see and continue from the current song.
    void shuffleList() {
        int totalSongs = countSongs();
        if (totalSongs <= 1) return;

        // Remember which song is currently playing (by title and artist)
        string playingTitle  = "";
        string playingArtist = "";
        if (current) {
            playingTitle  = current->song.title;
            playingArtist = current->song.artist;
        }

        // Collect all nodes into a vector so we can access them by index
        vector<Node*> nodes;
        Node* node = head;
        do {
            nodes.push_back(node);
            node = node->next;
        } while (node != head);

        // Fisher-Yates shuffle: swap the song DATA (not the pointers) randomly
        for (int i = totalSongs - 1; i > 0; i--) {
            int randomIndex = rand() % (i + 1);
            swap(nodes[i]->song, nodes[randomIndex]->song);
        }

        // If a song was playing, find which node now holds it and bring it to head
        if (!playingTitle.empty()) {
            node = head;
            do {
                if (node->song.title == playingTitle && node->song.artist == playingArtist) {
                    // Swap this song's data with the head node's data
                    swap(node->song, head->song);
                    break;
                }
                node = node->next;
            } while (node != head);

            // The current song is now at head - update the playing and browse pointers
            current      = head;
            browseCursor = head;
        }
    }

    // Sort all songs by one of four criteria (uses selection sort)
    // key: 0 = Title, 1 = Artist, 2 = Year, 3 = Duration
    void selectionSort(int key) {
        int totalSongs = countSongs();
        if (totalSongs <= 1) return;

        // Collect all nodes into a vector for easy index-based access
        vector<Node*> nodes;
        Node* node = head;
        do {
            nodes.push_back(node);
            node = node->next;
        } while (node != head);

        // Selection sort: find the smallest remaining item and move it to the front
        for (int i = 0; i < totalSongs - 1; i++) {
            int bestIndex = i;
            for (int j = i + 1; j < totalSongs; j++) {
                bool isSmaller = false;
                if      (key == 0) isSmaller = toLower(nodes[j]->song.title)    < toLower(nodes[bestIndex]->song.title);
                else if (key == 1) isSmaller = toLower(nodes[j]->song.artist)   < toLower(nodes[bestIndex]->song.artist);
                else if (key == 2) isSmaller = nodes[j]->song.year              < nodes[bestIndex]->song.year;
                else               isSmaller = nodes[j]->song.durationSeconds() < nodes[bestIndex]->song.durationSeconds();
                if (isSmaller) bestIndex = j;
            }
            if (bestIndex != i) swap(nodes[i]->song, nodes[bestIndex]->song);
        }
    }

    // Search for a song by title, artist, or genre (returns the first match)
    Node* searchSong(const string& query) {
        if (!head || query.empty()) return nullptr;
        string lowerQuery = toLower(query);
        Node*  node       = head;
        do {
            if (toLower(node->song.title).find(lowerQuery)  != string::npos ||
                toLower(node->song.artist).find(lowerQuery) != string::npos ||
                toLower(node->song.genre).find(lowerQuery)  != string::npos) {
                return node;
            }
            node = node->next;
        } while (node != head);
        return nullptr;
    }

    // Calculate the total play time of all songs and return it as a string
    string totalRuntime() {
        if (!head) return "0m 0s";
        int   totalSeconds = 0;
        int   songCount    = countSongs();
        Node* node         = head;
        for (int i = 0; i < songCount; i++) {
            totalSeconds += node->song.durationSeconds();
            node = node->next;
        }
        int hours   = totalSeconds / 3600;
        int minutes = (totalSeconds % 3600) / 60;
        int seconds = totalSeconds % 60;
        string result = "";
        if (hours > 0) result += to_string(hours) + "h ";
        result += to_string(minutes) + "m " + to_string(seconds) + "s";
        return result;
    }

    //  DISPLAY HELPERS

    // Print a full-width horizontal line made of the given character
    void printRule(char ch) {
        cout << CYN << string(SCREEN_WIDTH, ch) << RST;
        clearRestOfLine();
        cout << "\n";
    }

// Strip ANSI escape sequences for visible text length
string stripAnsi(string text) {
    string result;
    for (int i = 0; i < (int)text.size(); i++) {
        if (text[i] == '\033') {
            i++;
            while (i < (int)text.size() && text[i] != 'm') i++;
        } else {
            result += text[i];
        }
    }
    return result;
}

// Print text centered within SCREEN_WIDTH columns
void printCentered(const string& text) {
    string plain = stripAnsi(text);
    int padding = (SCREEN_WIDTH - (int)plain.size()) / 2;
    if (padding < 0) padding = 0;
    cout << string(padding, ' ') << text;
    clearRestOfLine();
    cout << "\n";
}

    // Format a number of seconds as "MM:SS"  (e.g., 125 => "02:05")
    string formatTime(int totalSeconds) const {
        if (totalSeconds < 0) totalSeconds = 0;
        int minutes = totalSeconds / 60;
        int seconds = totalSeconds % 60;
        string m = to_string(minutes);
        string s = to_string(seconds);
        if (m.size() < 2) m = "0" + m;
        if (s.size() < 2) s = "0" + s;
        return m + ":" + s;
    }

    // Build one row of text for a song in the list
    string buildSongRow(int index, Node* node, bool isBrowsed, bool isCurrentSong) {
        // Marker on the left side: ">(*" = browsed AND playing, ">> " = browsed, " * " = playing
        string marker;
        if      (isBrowsed && isCurrentSong) marker = ">(*";
        else if (isBrowsed)                  marker = ">> ";
        else if (isCurrentSong)              marker = " * ";
        else                                 marker = "   ";

        string durText = "[" + node->song.duration + "]";
        string suffix  = isBrowsed ? ("  " + durText + " <--") : ("  " + durText);

        string numberPrefix = to_string(index + 1) + ". \"";
        int    budget       = SCREEN_WIDTH - 1 - 3 - (int)numberPrefix.size() - 5 - (int)suffix.size();
        if (budget < 4) budget = 4;
        int titleMax  = budget * 6 / 10;
        int artistMax = budget - titleMax;

        string row = " " + marker + numberPrefix
                   + truncate(node->song.title, titleMax) + "\" by "
                   + truncate(node->song.artist, artistMax) + suffix;

        // Pad or trim so the row is exactly SCREEN_WIDTH characters wide
        if ((int)row.size() < SCREEN_WIDTH) row += string(SCREEN_WIDTH - row.size(), ' ');
        else if ((int)row.size() > SCREEN_WIDTH) row = row.substr(0, SCREEN_WIDTH);
        return row;
    }

    //  DRAW THE MAIN SCREEN

    void drawScreen() {
        if (firstDraw) {
            clearScreen();
            firstDraw = false;
        } else {
            moveCursorHome();
        }

        // Header
        printRule('=');
        printCentered(BOLD + YEL + "C++ Music Player" + RST);
        printRule('=');

        // Now Playing bar
        if (current && (audio.isPlaying() || audio.isPaused())) {
            int elapsed  = audio.elapsedSeconds();
            int total    = current->song.durationSeconds();
            int remaining = total - elapsed;
            int barWidth  = 34;
            int filled    = (total > 0) ? (elapsed * barWidth / total) : 0;
            if (filled > barWidth) filled = barWidth;
            bool ended = (total > 0 && elapsed >= total);

            string statusColor = paused ? YEL : (ended ? RED : GRN);
            string status = statusColor + (paused ? "[PAUSED]" : (ended ? "[ENDED]" : "[PLAYING]")) + RST;

            // Song title and artist line
            string nowLine = ">> \"" + truncate(current->song.title, 28)
                           + "\" by " + truncate(current->song.artist, 18);
            printCentered(BOLD + GRN + nowLine + RST);

            // Progress bar: "02:05 [########----------] -01:40 [PLAYING]"
            string bar = YEL + formatTime(elapsed) + RST + " [";
            if (filled > 0) bar += GRN + string(filled, '#') + RST;
            if (barWidth - filled > 0) bar += CYN + string(barWidth - filled, '-') + RST;
            bar += "] -" + YEL + formatTime(remaining) + RST + " " + status;
            printCentered(bar);
        } else {
            printCentered(DIM + "No song is currently playing." + RST);
            cout << "\n";
        }

        // Song count and total runtime
        printRule('-');
        int    songCount = countSongs();
        string info      = "Songs: " + to_string(songCount) + "  |  Total Runtime: " + totalRuntime();
        printCentered(YEL + info + RST);
        printRule('-');

        // Song list
        if (!head) {
            printCentered(DIM + YEL + "Song list is empty.  Press [A] to add a song." + RST);
        } else {
            int totalSongs = countSongs();

            int browseIndex = 0;
            int idx         = 0;
            Node* node      = head;
            do {
                if (node == browseCursor) browseIndex = idx;
                idx++;
                node = node->next;
            } while (node != head);

            int viewStart = browseIndex - VIEWPORT_SIZE / 2;
            if (viewStart < 0) viewStart = 0;
            if (viewStart + VIEWPORT_SIZE > totalSongs) {
                viewStart = totalSongs - VIEWPORT_SIZE;
                if (viewStart < 0) viewStart = 0;
            }
            int viewEnd = viewStart + VIEWPORT_SIZE;
            if (viewEnd > totalSongs) viewEnd = totalSongs;

            if (viewStart > 0) {
                printCentered(DIM + "... (" + to_string(viewStart) + " more above)" + RST);
            }

            node = head;
            for (int i = 0; i < viewStart; i++) node = node->next;

            for (int i = viewStart; i < viewEnd; i++) {
                bool isBrowsed    = (node == browseCursor);
                bool isCurrentSong = (current && node == current);
                string row = buildSongRow(i, node, isBrowsed, isCurrentSong);
                if (isBrowsed && isCurrentSong) cout << BOLD << BMAG;
                else if (isBrowsed) cout << BOLD << BWHT;
                else if (isCurrentSong) cout << GRN;
                cout << row;
                clearRestOfLine();
                cout << RST << "\n";
                node = node->next;
            }

            int below = totalSongs - viewEnd;
            if (below > 0) {
                printCentered(DIM + "... (" + to_string(below) + " more below)" + RST);
            }
        }

        // Controls hint at the bottom
        printRule('-');
        printCentered(CYN + "[UP/DOWN]" + RST + " Browse   " + CYN + "[LEFT/RIGHT]" + RST + " Seek -/+10s   " + CYN + "[ENTER]" + RST + " Play");
        printCentered(CYN + "[N]" + RST + " Next   " + CYN + "[B]" + RST + " Prev   " + CYN + "[SPACE]" + RST + " Pause   " + CYN + "[S]" + RST + " Stop   " + CYN + "[R]" + RST + " Random");
        printCentered(CYN + "[H]" + RST + " Shuffle   " + CYN + "[A]" + RST + " Add   " + CYN + "[7]" + RST + " Delete   " + CYN + "[F]" + RST + " Search   " + CYN + "[O]" + RST + " Sort");
        printCentered(CYN + "[P]" + RST + " Playlists   " + CYN + "[K]" + RST + " KTV Mode   " + CYN + "[W]" + RST + " Wrapped   " + CYN + "[Q]" + RST + " Quit");
        printRule('=');
    }

    //  PLAYBACK CONTROLS

    void startPlaying(Node* node) {
        if (!node) return;
        audio.stop();
        current = node;
        paused  = false;
        if (!node->song.filePath.empty() && audio.load(node->song.filePath)) {
            audio.play();
            node->song.playCount++;
            history.record(node->song);
        }
        browseCursor = node;
    }

    void stopPlaying() {
        audio.stop();
        current = nullptr;  // no song is active anymore
        paused  = false;
    }

    void togglePause() {
        if (!current) return;
        if (audio.isPaused()) {
            audio.resume();
            paused = false;
        } else if (audio.isPlaying()) {
            audio.pause();
            paused = true;
        }
    }

    //  ADD SONG

    void addSong() {
        clearScreen();
        showCursor(true);
        cout << string(SCREEN_WIDTH, '=') << "\n";
        cout << "  " << BOLD + YEL + "Add New Song" + RST << "\n";
        cout << string(SCREEN_WIDTH, '=') << "\n\n";
        cout << "  Enter the full path to the audio file (e.g., C:\\Music\\song.mp3):\n\n";

        string filePath;
        cout << "  File path : ";
        getline(cin, filePath);
        filePath = trim(filePath);

        // Try to guess the song title from the filename
        string guessTitle = filePath;
        size_t slashPos   = guessTitle.find_last_of("/\\");
        if (slashPos != string::npos) guessTitle = guessTitle.substr(slashPos + 1);
        size_t dotPos = guessTitle.rfind('.');
        if (dotPos != string::npos) guessTitle = guessTitle.substr(0, dotPos);
        // Replace underscores with spaces for readability
        for (int i = 0; i < (int)guessTitle.size(); i++) {
            if (guessTitle[i] == '_') guessTitle[i] = ' ';
        }

        cout << "\n  Auto-detected title: \"" << guessTitle << "\"\n";
        cout << "  Title (press Enter to keep as-is): ";
        string inputTitle;
        getline(cin, inputTitle);
        if (!inputTitle.empty()) guessTitle = trim(inputTitle);

        cout << "  Artist   : ";
        string artist;
        getline(cin, artist);
        artist = trim(artist);

        if (csv.isDuplicate(guessTitle, artist)) {
            cout << "\n  [!] This song is already in the playlist!\n  Press Enter to go back...";
            cin.get();
            showCursor(false);
            return;
        }

        cout << "  Album    : "; string album;    getline(cin, album);    album = trim(album);
        cout << "  Genre    : "; string genre;    getline(cin, genre);    genre = trim(genre);
        cout << "  Year     : "; int year = 0;    cin >> year;            cin.ignore();
        cout << "  Duration (MM:SS, e.g., 3:45): ";
        string duration;
        getline(cin, duration);
        duration = trim(duration);

        Song newSong(guessTitle, artist, album, genre, year, duration, filePath);
        insertAtEnd(newSong);
        csv.saveSong(newSong);
        if (!browseCursor) browseCursor = head;

        cout << "\n  [OK] Song added: \"" << guessTitle << "\"\n  Press Enter to continue...";
        cin.get();
        showCursor(false);
        firstDraw = true;
    }

    //  DELETE SONG

    void deleteSong() {
        if (!browseCursor) {
            cout << "  No song is selected. Use the arrow keys to highlight one.\n";
            sleepMs(800);
            return;
        }

        clearScreen();
        showCursor(false);
        cout << string(SCREEN_WIDTH, '=') << "\n";
        cout << "  " << BOLD + RED + "DELETE" + RST << ": \"" << browseCursor->song.title
             << "\" by "       << browseCursor->song.artist << "\n";
        cout << string(SCREEN_WIDTH, '=') << "\n\n";
        cout << "  Are you sure? Press Y to confirm, any other key to cancel: ";
        showCursor(true);
        char choice = (char)_getch();
        cout << choice << "\n";
        showCursor(false);

        if (choice != 'y' && choice != 'Y') {
            cout << "  Cancelled.\n";
            sleepMs(600);
            firstDraw = true;
            return;
        }

        // Stop playback if we are deleting the song that is currently playing
        if (current == browseCursor) stopPlaying();

        // Also remove the song from all playlists
        string key = makeKey(browseCursor->song);
        for (int p = 0; p < (int)playlists.size(); p++) {
            for (int i = 0; i < (int)playlists[p].songKeys.size(); i++) {
                if (playlists[p].songKeys[i] == key) {
                    playlists[p].songKeys.erase(playlists[p].songKeys.begin() + i);
                    i--;
                }
            }
        }

        browseCursor = removeNode(browseCursor);
        if (!browseCursor && head) browseCursor = head;

        csv.rewriteAll(head);
        cout << "  Song deleted.\n";
        sleepMs(700);
        firstDraw = true;
    }

    //  SEARCH

    void searchMenu() {
        clearScreen();
        showCursor(true);
        cout << string(SCREEN_WIDTH, '=') << "\n  " << BOLD + YEL + "Search" + RST << "\n" << string(SCREEN_WIDTH, '=') << "\n\n";
        cout << "  Type a title, artist name, or genre: ";
        string query;
        getline(cin, query);

        Node* found = searchSong(query);
        if (found) {
            browseCursor = found;
            cout << "\n  Found: \"" << found->song.title << "\" by " << found->song.artist << "\n";
        } else {
            cout << "\n  No match found for \"" << query << "\".\n";
        }

        cout << "\n  Press Enter to return...";
        cin.get();
        showCursor(false);
        firstDraw = true;
    }

    //  SORT

    void sortMenu() {
        clearScreen();
        showCursor(true);
        cout << string(SCREEN_WIDTH, '=') << "\n  " << BOLD + YEL + "Sort Songs" + RST << "\n" << string(SCREEN_WIDTH, '=') << "\n\n";
        cout << "  [1] Title A-Z\n";
        cout << "  [2] Artist A-Z\n";
        cout << "  [3] Year (oldest first)\n";
        cout << "  [4] Duration (shortest first)\n";
        cout << "  [0] Cancel\n\n";
        cout << "  Your choice: ";
        char choice = (char)_getch();
        cout << choice << "\n";

        int sortKey = -1;
        if      (choice == '1') sortKey = 0;
        else if (choice == '2') sortKey = 1;
        else if (choice == '3') sortKey = 2;
        else if (choice == '4') sortKey = 3;

        if (sortKey >= 0) {
            selectionSort(sortKey);
            browseCursor = head;
            cout << "\n  Done! Songs have been sorted.\n";
        }

        sleepMs(700);
        showCursor(false);
        firstDraw = true;
    }

    //  PLAYLIST HELPERS

    Node* findNodeByKey(const string& key) {
        if (!head) return nullptr;
        size_t sepPos = key.find('|');
        string title  = (sepPos != string::npos) ? key.substr(0, sepPos) : key;
        string artist = (sepPos != string::npos) ? key.substr(sepPos + 1) : "";
        Node* node = head;
        do {
            if (node->song.title == title && node->song.artist == artist) return node;
            node = node->next;
        } while (node != head);
        return nullptr;
    }

    string keyTitle(const string& key) {
        size_t sep = key.find('|');
        return (sep != string::npos) ? key.substr(0, sep) : key;
    }

    string keyArtist(const string& key) {
        size_t sep = key.find('|');
        return (sep != string::npos) ? key.substr(sep + 1) : "";
    }

    //  PLAYLIST SONGS VIEW  --  browse and play songs inside a playlist

    void showPlaylistSongs(int plIndex) {
        Playlist& pl = playlists[plIndex];
        if (playlistBrowseIdx >= (int)pl.songKeys.size()) playlistBrowseIdx = 0;

        while (true) {
            clearScreen();
            showCursor(false);

            int total = (int)pl.songKeys.size();

            printRule('=');
            cout << "  " << BOLD + YEL + "Playlist: " + pl.name + RST << " (" << total << " songs)\n";
            printRule('=');

            if (total == 0) {
                cout << "\n  (No songs yet. Use [A] to add the highlighted song.)\n\n";
            } else {
                // Viewport
                int viewSize = 12;
                int viewStart = playlistBrowseIdx - viewSize / 2;
                if (viewStart < 0) viewStart = 0;
                if (viewStart + viewSize > total) viewStart = max(0, total - viewSize);
                int viewEnd = min(viewStart + viewSize, total);

                if (viewStart > 0)
                    cout << "  ... (" << viewStart << " more above)\n";

                for (int i = viewStart; i < viewEnd; i++) {
                    string title  = keyTitle(pl.songKeys[i]);
                    string artist = keyArtist(pl.songKeys[i]);
                    string markerColor = (i == playlistBrowseIdx) ? (CYN + ">>" + RST) : "  ";
                    cout << "  " << markerColor << " " << (i + 1) << ". \""
                         << truncate(title, 30) << "\" by " << truncate(artist, 20) << "\n";
                }

                int below = total - viewEnd;
                if (below > 0)
                    cout << "  ... (" << below << " more below)\n";
            }

            cout << "\n";
            cout << "  [UP/DOWN] Browse   [ENTER] Play   [A] Add songs\n";
            cout << "  [S] Stop   [SPACE] Pause   [K] KTV   [R] Remove   [C] Clear   [0] Back\n\n";
            cout << "  Choice: ";

            showCursor(true);
            int choice = _getch();
            cout << (char)choice << "\n";
            showCursor(false);

            if (choice == '0') break;

            else if (choice == 0 || choice == 224) {
                int k2 = _getch();
                if (k2 == 72) { // UP
                    if (playlistBrowseIdx > 0) playlistBrowseIdx--;
                } else if (k2 == 80) { // DOWN
                    if (playlistBrowseIdx < total - 1) playlistBrowseIdx++;
                }
            }

            else if (choice == 13) { // ENTER - play the song
                if (total == 0) continue;
                string key = pl.songKeys[playlistBrowseIdx];
                Node* found = findNodeByKey(key);
                if (found) {
                    startPlaying(found);
                    if (!maybeLaunchKtv(found)) {
                        cout << "\n  Now playing: \"" << found->song.title << "\"\n";
                        sleepMs(800);
                    }
                } else {
                    cout << "\n  [!] Song not found in library.\n";
                    sleepMs(800);
                }
            }

            else if (choice == 'a' || choice == 'A') {
                if (!head) {
                    cout << "\n  No songs in library.\n";
                    sleepMs(800);
                    continue;
                }
                // Collect all songs not already in this playlist
                vector<Node*> available;
                Node* node = head;
                do {
                    string k = makeKey(node->song);
                    bool found = false;
                    for (int i = 0; i < total; i++) {
                        if (pl.songKeys[i] == k) { found = true; break; }
                    }
                    if (!found) available.push_back(node);
                    node = node->next;
                } while (node != head);

                if (available.empty()) {
                    cout << "\n  All songs are already in this playlist.\n";
                    sleepMs(1000);
                    continue;
                }

                // Show available list inline, no separate screen
                cout << "\n";
                printRule('-');
                cout << "  Add songs to \"" << pl.name << "\" (0 when done):\n";
                for (int i = 0; i < (int)available.size(); i++) {
                    cout << "  " << CYN << "[" << (i + 1) << "]" << RST << " \""
                         << truncate(available[i]->song.title, 28)
                         << "\" by " << truncate(available[i]->song.artist, 18) << "\n";
                }
                cout << "\n";
                while (true) {
                    cout << "  Number: ";
                    showCursor(true);
                    string input;
                    getline(cin, input);
                    showCursor(false);
                    int num = atoi(input.c_str());
                    if (num <= 0 || num > (int)available.size()) break;
                    pl.songKeys.push_back(makeKey(available[num - 1]->song));
                    cout << "  Added: \"" << available[num - 1]->song.title << "\"\n";
                    if (total == 0) playlistBrowseIdx = 0;
                    // Refresh total after adding
                    total = (int)pl.songKeys.size();
                }
            }

            else if (choice == 'r' || choice == 'R') {
                if (total == 0) {
                    cout << "\n  Playlist is empty.\n";
                    sleepMs(700);
                    continue;
                }
                cout << "\n  Remove # (1-" << total << "): ";
                showCursor(true);
                int num; cin >> num; cin.ignore();
                showCursor(false);
                if (num >= 1 && num <= total) {
                    string title = keyTitle(pl.songKeys[num - 1]);
                    pl.songKeys.erase(pl.songKeys.begin() + (num - 1));
                    cout << "  Removed: \"" << title << "\"\n";
                    if (playlistBrowseIdx >= (int)pl.songKeys.size())
                        playlistBrowseIdx = max(0, (int)pl.songKeys.size() - 1);
                } else {
                    cout << "  Invalid.\n";
                }
                sleepMs(800);
            }

            else if (choice == 'c' || choice == 'C') {
                pl.songKeys.clear();
                playlistBrowseIdx = 0;
                cout << "\n  Playlist cleared.\n";
                sleepMs(700);
            }

            else if (choice == 's' || choice == 'S') {
                if (current) {
                    stopPlaying();
                    cout << "\n  Stopped.\n";
                    sleepMs(400);
                }
            }

            else if (choice == ' ') {
                if (current) {
                    togglePause();
                    cout << "\n  " << (audio.isPaused() ? "Paused." : "Resumed.") << "\n";
                    sleepMs(400);
                }
            }

            else if (choice == 'k' || choice == 'K') {
                ktvMode();
            }
        }
        firstDraw = true;
    }

    //  PLAYLIST MANAGER  --  main menu for creating / selecting playlists

    void playlistMenu() {
        while (true) {
            clearScreen();
            showCursor(false);

            printRule('=');
            printCentered(BOLD + YEL + "PLAYLIST MANAGER" + RST);
            printRule('=');

            if (playlists.empty()) {
                cout << "\n  No playlists yet.\n\n";
            } else {
                cout << "\n";
                for (int i = 0; i < (int)playlists.size(); i++) {
                    cout << "  [" << (i + 1) << "] " << playlists[i].name
                         << " (" << playlists[i].songKeys.size() << " songs)\n";
                }
            }

            cout << "\n";
            cout << "  [N] New Playlist   [R] Rename   [D] Delete\n";
            cout << "  [0] Back to main screen\n\n";
            cout << "  Choice: ";

            showCursor(true);
            char choice = (char)_getch();
            cout << choice << "\n";
            showCursor(false);

            if (choice == '0') break;

            else if (choice == 'n' || choice == 'N') {
                cout << "\n  Playlist name: ";
                showCursor(true);
                string name;
                getline(cin, name);
                name = trim(name);
                showCursor(false);
                if (!name.empty()) {
                    playlists.push_back({name, {}});
                    cout << "  Created: \"" << name << "\"\n";
                } else {
                    cout << "  Name cannot be empty.\n";
                }
                sleepMs(700);
            }

            else if (choice == 'r' || choice == 'R') {
                if (playlists.empty()) {
                    cout << "\n  No playlists to rename.\n";
                    sleepMs(700);
                    continue;
                }
                cout << "\n  Rename which? (1-" << playlists.size() << "): ";
                showCursor(true);
                int num; cin >> num; cin.ignore();
                showCursor(false);
                if (num >= 1 && num <= (int)playlists.size()) {
                    cout << "  New name: ";
                    showCursor(true);
                    string newName;
                    getline(cin, newName);
                    newName = trim(newName);
                    showCursor(false);
                    if (!newName.empty()) {
                        playlists[num - 1].name = newName;
                        cout << "  Renamed.\n";
                    } else {
                        cout << "  Name cannot be empty.\n";
                    }
                } else {
                    cout << "  Invalid.\n";
                }
                sleepMs(700);
            }

            else if (choice == 'd' || choice == 'D') {
                if (playlists.empty()) {
                    cout << "\n  No playlists to delete.\n";
                    sleepMs(700);
                    continue;
                }
                cout << "\n  Delete which? (1-" << playlists.size() << "): ";
                showCursor(true);
                int num; cin >> num; cin.ignore();
                showCursor(false);
                if (num >= 1 && num <= (int)playlists.size()) {
                    cout << "  Delete \"" << playlists[num - 1].name << "\"? (Y/N): ";
                    showCursor(true);
                    char confirm = (char)_getch();
                    cout << confirm << "\n";
                    showCursor(false);
                    if (confirm == 'y' || confirm == 'Y') {
                        playlists.erase(playlists.begin() + (num - 1));
                        cout << "  Deleted.\n";
                    } else {
                        cout << "  Cancelled.\n";
                    }
                } else {
                    cout << "  Invalid.\n";
                }
                sleepMs(700);
            }

            else if (choice >= '1' && choice <= '9') {
                int idx = choice - '1';
                if (idx < (int)playlists.size()) {
                    showPlaylistSongs(idx);
                } else {
                    cout << "\n  Number not in list. Enter 1-" << playlists.size() << ": ";
                    showCursor(true);
                    int num; cin >> num; cin.ignore();
                    showCursor(false);
                    if (num >= 1 && num <= (int)playlists.size()) showPlaylistSongs(num - 1);
                    else { cout << "  Invalid.\n"; sleepMs(700); }
                }
            }
        }
        firstDraw = true;
    }

    //  KTV / LYRICS MODE

    // Word-wrap a lyric line so each wrapped line fits within maxWidth characters.
    // Words are split on spaces; the result is a vector of display lines.
    vector<string> wrapLyric(const string& text, int maxWidth) {
        vector<string> result;
        if (text.empty()) { result.push_back(""); return result; }

        // Split the text into individual words
        vector<string> words;
        string word;
        for (int i = 0; i <= (int)text.size(); i++) {
            if (i == (int)text.size() || text[i] == ' ') {
                if (!word.empty()) { words.push_back(word); word = ""; }
            } else {
                word += text[i];
            }
        }

        string currentLine;
        for (int i = 0; i < (int)words.size(); i++) {
            string candidate = currentLine.empty() ? words[i] : currentLine + " " + words[i];
            if ((int)candidate.size() <= maxWidth) {
                currentLine = candidate;
            } else {
                if (!currentLine.empty()) result.push_back(currentLine);
                // If a single word exceeds maxWidth, hard-break it
                if ((int)words[i].size() > maxWidth) {
                    string w = words[i];
                    while ((int)w.size() > maxWidth) {
                        result.push_back(w.substr(0, maxWidth));
                        w = w.substr(maxWidth);
                    }
                    currentLine = w;
                } else {
                    currentLine = words[i];
                }
            }
        }
        if (!currentLine.empty()) result.push_back(currentLine);
        return result;
    }

    // Draw the KTV screen in-place (moveCursorHome for flicker-free update).
    // The lyric slot is ALWAYS exactly LYRIC_SLOT_ROWS rows tall so every
    // element below it (the bar, the footer) stays pinned to the same screen
    // row on every redraw — which prevents ghost lines.
    static const int LYRIC_SLOT_ROWS = 4;

    void drawKtvScreen(const string& songTitle,
                       const vector<string>& lyricLines,
                       int elapsed, int total,
                       bool isPausedState,
                       int stageWidth) {

        moveCursorHome();

        // ── Header ──────────────────────────────────────────────────────────
        printRule('=');
        printCentered(MAG + BOLD + "KTV" + RST + "  -  " + BOLD + YEL + songTitle + RST);
        printRule('=');
        cout << "\n";

        // ── Controls hint ───────────────────────────────────────────────────
        printCentered(DIM + "[LEFT/RIGHT] Seek -/+10s   [SPACE] Pause   [Any other key] Exit" + RST);
        cout << "\n";

        // ── Lyric stage ─────────────────────────────────────────────────────
        string stageLine = CYN + string(stageWidth, '-') + RST;
        cout << "  " << stageLine << "\n";
        cout << "\n";

        int topPad    = (LYRIC_SLOT_ROWS - (int)lyricLines.size()) / 2;
        if (topPad < 0) topPad = 0;
        int bottomPad = LYRIC_SLOT_ROWS - (int)lyricLines.size() - topPad;
        if (bottomPad < 0) bottomPad = 0;

        for (int i = 0; i < topPad; i++) {
            clearRestOfLine();
            cout << "\n";
        }
        for (int i = 0; i < (int)lyricLines.size() && i < LYRIC_SLOT_ROWS; i++) {
            int padding = (stageWidth - (int)lyricLines[i].size()) / 2;
            if (padding < 0) padding = 0;
            cout << "  " << string(padding, ' ') << BOLD + BYEL + lyricLines[i] + RST;
            clearRestOfLine();
            cout << "\n";
        }
        for (int i = 0; i < bottomPad; i++) {
            clearRestOfLine();
            cout << "\n";
        }

        cout << "\n";
        cout << "  " << stageLine << "\n";
        cout << "\n";

        // ── Centered playback bar ────────────────────────────────────────────
        int remaining = total - elapsed;
        int barWidth  = 30;
        int filled    = (total > 0) ? (elapsed * barWidth / total) : 0;
        if (filled > barWidth) filled = barWidth;

        string statusColor = isPausedState ? YEL : GRN;
        string status = statusColor + (isPausedState ? "[PAUSED]" : "[PLAYING]") + RST;
        string bar    = YEL + formatTime(elapsed) + RST + " [";
        if (filled > 0) bar += GRN + string(filled, '#') + RST;
        if (barWidth - filled > 0) bar += CYN + string(barWidth - filled, '-') + RST;
        bar += "] -" + YEL + formatTime(remaining < 0 ? 0 : remaining) + RST + " " + status;

        string plainBar = stripAnsi(bar);
        int padding = (SCREEN_WIDTH - (int)plainBar.size()) / 2;
        if (padding < 0) padding = 0;
        cout << string(padding, ' ') << bar;
        clearRestOfLine();
        cout << "\n";

        printRule('=');
    }

    // Shared KTV playback loop – runs lyrics display while the song plays.
    // Blocks until the song ends or the user presses any key (except Space/arrows).
    void runKtvLoop(Node* node, const string& songTitle, LyricsEngine& songLyrics) {
        int stageWidth = SCREEN_WIDTH - 4;
        string              lastLine;
        vector<string>      lastWrapped;
        bool                ktvPaused = false;

        clearScreen();

        while (audio.isPlaying() || audio.isPaused()) {
            int    elapsed     = audio.elapsedSeconds();
            int    total       = node->song.durationSeconds();
            string currentLine = songLyrics.getLine(elapsed);

            if (currentLine != lastLine) {
                lastLine    = currentLine;
                lastWrapped = wrapLyric(currentLine, stageWidth);
            }

            drawKtvScreen(songTitle,
                          lastWrapped, elapsed, total, ktvPaused, stageWidth);

            if (_kbhit()) {
                int k = _getch();

                if (k == 0 || k == 224) {
                    int k2 = _getch();
                    if (k2 == 75) {
                        int pos = audio.elapsedSeconds() - 10;
                        audio.seek(pos);
                    } else if (k2 == 77) {
                        int pos = audio.elapsedSeconds() + 10;
                        if (total > 0 && pos >= total) pos = total - 2;
                        audio.seek(pos);
                    }
                    lastLine = "";
                    continue;
                }

                if (k == ' ') {
                    if (audio.isPaused()) {
                        audio.resume();
                        ktvPaused = false;
                    } else {
                        audio.pause();
                        ktvPaused = true;
                    }
                    continue;
                }

                break;
            }
            sleepMs(200);
        }
        firstDraw = true;
    }

    // Derive lyrics CSV path from the song's audio file path.
    // e.g. "music/alipin.mp3" → "lyrics/alipin.csv" if that file exists.
    string getLyricsCsv(const string& filePath) {
        size_t slashPos = filePath.find_last_of("/\\");
        string filename = (slashPos != string::npos) ? filePath.substr(slashPos + 1) : filePath;
        size_t dotPos = filename.rfind('.');
        string base = (dotPos != string::npos) ? filename.substr(0, dotPos) : filename;
        string csvPath = "lyrics/" + base + ".csv";
        ifstream test(csvPath.c_str());
        if (test.is_open()) {
            test.close();
            return csvPath;
        }
        return "";
    }

    // Auto-launch KTV mode if this song has a matching lyrics entry.
    // Returns true if KTV was launched (blocks until done), false if no lyrics found.
    bool maybeLaunchKtv(Node* node) {
        if (!node) return false;
        string lowerTitle = toLower(node->song.title);
        for (int i = 0; i < KTV_COUNT; i++) {
            if (lowerTitle.find(toLower(ktvLibrary[i].songTitle)) != string::npos) {
                LyricsEngine songLyrics;
                if (songLyrics.load(ktvLibrary[i].csvFile)) {
                    startPlaying(node);
                    runKtvLoop(node, ktvLibrary[i].songTitle, songLyrics);
                    return true;
                }
            }
        }
        // Fallback: auto-detect from file path (just need to drop <name>.csv in lyrics/)
        string csvPath = getLyricsCsv(node->song.filePath);
        if (!csvPath.empty()) {
            LyricsEngine songLyrics;
            if (songLyrics.load(csvPath)) {
                startPlaying(node);
                runKtvLoop(node, node->song.title, songLyrics);
                return true;
            }
        }
        return false;
    }

    void ktvMode() {
        clearScreen();
        showCursor(false);
        printRule('=');
        printCentered(BOLD + YEL + "KTV / LYRICS MODE" + RST);
        printRule('=');

        // Show all available KTV songs from ktvLibrary
        cout << "\n  " << GRN + BOLD + "Available songs:" + RST << "\n\n";
        for (int i = 0; i < KTV_COUNT; i++) {
            cout << "  " << CYN << "[" << (i + 1) << "]" << RST << " " << ktvLibrary[i].songTitle << "\n";
        }
        cout << "\n  " << DIM << "[0] Cancel" << RST << "\n\n  Choose a song: ";

        showCursor(true);
        int choice = 0;
        cin >> choice;
        cin.ignore();
        showCursor(false);

        if (choice < 1 || choice > KTV_COUNT) {
            firstDraw = true;
            return;
        }

        int ktvIndex = choice - 1;

        // Try to load the lyrics CSV file for the chosen song
        LyricsEngine songLyrics;
        if (!songLyrics.load(ktvLibrary[ktvIndex].csvFile)) {
            cout << "\n  [!] Could not open the lyrics file: " << ktvLibrary[ktvIndex].csvFile << "\n";
            cout << "  Make sure the CSV file is in the same folder as duckduckplay.exe.\n\n";
            cout << "  Press Enter to return...";
            showCursor(true);
            cin.get();
            showCursor(false);
            firstDraw = true;
            return;
        }

        // Search for the matching song in the playlist
        Node* ktvNode = nullptr;
        if (head) {
            Node* node = head;
            string searchFor = toLower(ktvLibrary[ktvIndex].songTitle);
            do {
                if (toLower(node->song.title).find(searchFor) != string::npos) {
                    ktvNode = node;
                    break;
                }
                node = node->next;
            } while (node != head);
        }

        if (!ktvNode) {
            cout << "\n  [!] Song not found in your playlist: \"" << ktvLibrary[ktvIndex].songTitle << "\"\n";
            cout << "  Add it first using [A] from the main screen.\n\n";
            cout << "  Press Enter to return...";
            showCursor(true);
            cin.get();
            showCursor(false);
            firstDraw = true;
            return;
        }

        startPlaying(ktvNode);
        runKtvLoop(ktvNode, ktvLibrary[ktvIndex].songTitle, songLyrics);
    }


public:
    MusicPlayer()
        : head(nullptr), current(nullptr), browseCursor(nullptr),
          paused(false), firstDraw(true), playlistBrowseIdx(0)
    {
        srand((unsigned)time(nullptr));
        csv.ensureCSV();
        loadFromCSV();
    }

    // Load all songs from playlist.csv into the linked list
    void loadFromCSV() {
        Song songs[MAX_SONGS];
        int  count = csv.loadSongs(songs, MAX_SONGS);
        for (int i = 0; i < count; i++) {
            insertAtEnd(songs[i]);
        }
        if (head && !browseCursor) browseCursor = head;
    }

    //  MAIN LOOP  --  handles key presses and redraws the screen
    void run() {
        showCursor(false);

        while (true) {
            drawScreen();

            // Wait up to 500ms for a key press, checking every 100ms
            bool keyPressed = false;
            for (int i = 0; i < 5 && !keyPressed; i++) {
                if (_kbhit()) keyPressed = true;
                else sleepMs(100);
            }
            if (!keyPressed) continue;

            int key = _getch();

            // Arrow keys send two bytes: first 0 or 224, then a direction code
            if (key == 0 || key == 224) {
                int key2 = _getch();

                if (key2 == 72) {
                    // UP arrow - move the highlight one song up
                    if (browseCursor) browseCursor = browseCursor->prev;
                }
                else if (key2 == 80) {
                    // DOWN arrow - move the highlight one song down
                    if (browseCursor) browseCursor = browseCursor->next;
                }
                else if (key2 == 75) {
                    // LEFT arrow - jump 10 seconds backward in the current song
                    if (current && (audio.isPlaying() || audio.isPaused())) {
                        int newPosition = audio.elapsedSeconds() - 10;
                        audio.seek(newPosition); // seek() clamps to 0 if negative
                    }
                }
                else if (key2 == 77) {
                    // RIGHT arrow - jump 10 seconds forward in the current song
                    if (current && (audio.isPlaying() || audio.isPaused())) {
                        int newPosition = audio.elapsedSeconds() + 10;
                        int songLength  = current->song.durationSeconds();
                        // Don't seek past the last 2 seconds of the song
                        if (songLength > 0 && newPosition >= songLength) {
                            newPosition = songLength - 2;
                        }
                        audio.seek(newPosition);
                    }
                }
                continue;
            }

            // Regular (non-arrow) keys
            switch (key) {

                case 13:   // Enter - play the highlighted song
                    if (browseCursor) startPlaying(browseCursor);
                    break;

                case ' ':  // Space - pause or resume
                    togglePause();
                    break;

                case 'a': case 'A':   // Add a new song
                    showCursor(true);
                    addSong();
                    showCursor(false);
                    if (!browseCursor && head) browseCursor = head;
                    break;

                case '7':  // Delete the highlighted song
                    deleteSong();
                    break;

                case 's': case 'S':   // Stop playback
                    stopPlaying();
                    break;

                case 'n': case 'N': {  // Next song
                    Node* nextSong = current ? current->next : (head ? head : nullptr);
                    if (nextSong) startPlaying(nextSong);
                    break;
                }

                case 'b': case 'B': {  // Previous song
                    Node* prevSong = current ? current->prev : (head ? head->prev : nullptr);
                    if (prevSong) startPlaying(prevSong);
                    break;
                }

                case 'r': case 'R': {  // Play a random song
                    if (!head) break;
                    int totalSongs   = countSongs();
                    int randomIndex  = rand() % totalSongs;
                    Node* node       = head;
                    for (int i = 0; i < randomIndex; i++) node = node->next;
                    startPlaying(node);
                    break;
                }

                case 'h': case 'H':   // Shuffle all songs
                    shuffleList();
                    break;

                case 'f': case 'F':   // Search
                    searchMenu();
                    break;

                case 'o': case 'O':   // Sort
                    sortMenu();
                    break;

                case 'p': case 'P':   // Custom Playlist
                    playlistMenu();
                    break;

                case 'k': case 'K':   // KTV / Lyrics Mode
                    ktvMode();
                    break;

                case 'w': case 'W':   // Spotify-Wrapped summary
                    history.showWrapped();
                    firstDraw = true;
                    break;

                case 'q': case 'Q':
                case 27:              // Q or Escape - quit
                    stopPlaying();
                    clearScreen();
                    showCursor(true);
                    cout << "Goodbye!\n";
                    return;
            }
        }
    }
};

//  MAIN

int main() {
    enableAnsi();
    MusicPlayer player;
    player.run();
    return 0;
}