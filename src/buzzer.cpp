#include "buzzer.h"
#include "config.h"

// ============================================================
// Non-blocking buzzer via ESP32 LEDC PWM
// ESP32 does not support Arduino tone() — use LEDC channel
// ============================================================

#define BUZZER_CHANNEL    0
#define BUZZER_RESOLUTION 8

struct Note {
    uint16_t freq;      // Hz (0 = silence/pause)
    uint16_t duration;  // ms
};

// --- Tone Sequences ---

static const Note seq_unlock[] = {
    {1000, 100}, {0, 80}, {1000, 100}
};

static const Note seq_denied[] = {
    {300, 600}
};

static const Note seq_lockout[] = {
    {800, 200}, {0, 50}, {500, 200}, {0, 50}, {300, 300}
};

static const Note seq_enroll[] = {
    {600, 150}, {0, 60}, {900, 150}, {0, 60}, {1200, 200}
};

static const Note seq_admin_enter[] = {
    {523, 150}, {0, 40}, {659, 150}, {0, 40}, {784, 150}, {0, 40}, {1047, 250}
};

static const Note seq_admin_exit[] = {
    {784, 150}, {0, 60}, {523, 200}
};

static const Note seq_master_set[] = {
    {523, 120}, {0, 40}, {659, 120}, {0, 40}, {784, 120}, {0, 40},
    {1047, 200}, {0, 80}, {784, 100}, {0, 40}, {1047, 350}
};

// --- Playback state ---
static const Note* _currentSeq   = nullptr;
static uint8_t     _seqLength    = 0;
static uint8_t     _seqIndex     = 0;
static unsigned long _noteStart  = 0;
static bool        _playing      = false;

static void buzzerTone(uint16_t freq) {
    ledcWriteTone(BUZZER_CHANNEL, freq);
}

static void buzzerSilence() {
    ledcWriteTone(BUZZER_CHANNEL, 0);
}

static void startSequence(const Note* seq, uint8_t len) {
    _currentSeq = seq;
    _seqLength  = len;
    _seqIndex   = 0;
    _playing    = true;
    _noteStart  = millis();

    if (seq[0].freq > 0) {
        buzzerTone(seq[0].freq);
    } else {
        buzzerSilence();
    }
}

void buzzerInit() {
    ledcSetup(BUZZER_CHANNEL, 2000, BUZZER_RESOLUTION);
    ledcAttachPin(BUZZER_PIN, BUZZER_CHANNEL);
    buzzerSilence();
}

void buzzerPlay(BuzzerTone t) {
    switch (t) {
        case TONE_UNLOCK:
            startSequence(seq_unlock, sizeof(seq_unlock) / sizeof(Note));
            break;
        case TONE_DENIED:
            startSequence(seq_denied, sizeof(seq_denied) / sizeof(Note));
            break;
        case TONE_LOCKOUT:
            startSequence(seq_lockout, sizeof(seq_lockout) / sizeof(Note));
            break;
        case TONE_ENROLL_SUCCESS:
            startSequence(seq_enroll, sizeof(seq_enroll) / sizeof(Note));
            break;
        case TONE_ADMIN_ENTER:
            startSequence(seq_admin_enter, sizeof(seq_admin_enter) / sizeof(Note));
            break;
        case TONE_ADMIN_EXIT:
            startSequence(seq_admin_exit, sizeof(seq_admin_exit) / sizeof(Note));
            break;
        case TONE_MASTER_SET:
            startSequence(seq_master_set, sizeof(seq_master_set) / sizeof(Note));
            break;
        default:
            break;
    }
}

void buzzerLoop() {
    if (!_playing || !_currentSeq) return;

    unsigned long elapsed = millis() - _noteStart;
    if (elapsed >= _currentSeq[_seqIndex].duration) {
        _seqIndex++;
        if (_seqIndex >= _seqLength) {
            buzzerSilence();
            _playing    = false;
            _currentSeq = nullptr;
            return;
        }
        _noteStart = millis();
        if (_currentSeq[_seqIndex].freq > 0) {
            buzzerTone(_currentSeq[_seqIndex].freq);
        } else {
            buzzerSilence();
        }
    }
}

bool buzzerBusy() {
    return _playing;
}
