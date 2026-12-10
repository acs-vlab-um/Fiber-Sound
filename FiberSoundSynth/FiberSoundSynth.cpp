#define NOMINMAX              // Evita conflitti tra le macro min/max di Windows e std::min/std::max
#include <windows.h>          // API Win32 per gestione porta seriale, thread e temporizzazione
#include <mmsystem.h>         // API Windows Multimedia (waveOut*) per la sintesi audio PCM
#include <conio.h>            // Funzioni _kbhit() e _getch() per intercettare la pressione di Invio
#include <iostream>           // Input/output su console standard (std::cout, std::cerr)
#include <string>             // Gestione stringhe per il buffering dei dati seriali
#include <cmath>              // Funzione std::sin() per la generazione dell'onda sinusoidale
#include <atomic>             // Variabili atomiche thread-safe per condividere lo stato tra i thread
#include <thread>             // Gestione del thread dedicato all'uscita audio (std::thread)
#include <algorithm>          // Funzioni std::min() e std::max()

#pragma comment(lib, "winmm.lib") // Collega automaticamente la libreria multimediale winmm.lib su MSVC

// --- PARAMETRI DI CONFIGURAZIONE ---
static const char* SERIAL_PORT_NAME = "COM5"; // Porta seriale virtuale associata ad Arduino UNO R4 WiFi
static const DWORD BAUD_RATE = CBR_115200;    // Velocità di trasmissione seriale (115200 bit/s)
static const int SAMPLE_RATE = 44100;         // Frequenza di campionamento audio (44.1 kHz, qualità CD)
static const int BITS_PER_SAMPLE = 16;        // Risoluzione del campione audio PCM (16 bit con segno)
static const int CHANNELS = 1;                // Audio mono (1 canale)
static const int BUFFER_SAMPLES = 1024;       // Numero di campioni per ciascun buffer audio
static const int NUM_BUFFERS = 3;             // Numero di buffer in coda (compromesso tra latenza e fluidità)

// Soglie di calibrazione ricavate dalle letture analogiche reali del sensore ottico
static const double SILENCE_LOW = 15.0;      // Valore minimo valido per considerare il sensore attivo
static const double SILENCE_HIGH = 950.0;     // Valore massimo valido per considerare il sensore attivo
static const double SENSOR_MIN = 25.0;      // Estremo inferiore della mappatura verso la frequenza minima
static const double SENSOR_MAX = 120.0;     // Estremo superiore della mappatura verso la frequenza massima
static const double MIN_FREQ = 180.0;         // Frequenza minima generata dal sintetizzatore (in Hz)
static const double MAX_FREQ = 950.0;         // Frequenza massima generata dal sintetizzatore (in Hz)
static const double MASTER_VOLUME = 0.22;     // Guadagno generale di uscita per evitare clipping/distorsione

// Parametri di filtraggio e smorzamento per stabilizzare tono e risposta
static const double EMA_ALPHA = 0.22;         // Fattore di smoothing del filtro esponenziale (EMA) sul sensore
static const double AUDIO_SLEW = 0.012;       // Velocità di interpolazione per sample di frequenza e guadagno
static const double PI_CONST = 3.14159265358979323846; // Costante pi greco per il calcolo della fase

// --- STATO CONDIVISO TRA THREAD SERIALE/UI E THREAD AUDIO ---
std::atomic<bool> g_running{ true };            // Flag globale di esecuzione del programma
std::atomic<double> g_targetFreq{ 440.0 };      // Frequenza bersaglio calcolata dal valore del sensore (Hz)
std::atomic<double> g_targetGain{ 0.0 };        // Guadagno bersaglio (1.0 se attivo, 0.0 in stato di silenzio)
std::atomic<int> g_lastRaw{ 0 };                // Ultimo valore grezzo (raw) ricevuto da Arduino
std::atomic<bool> g_isActive{ false };          // Indica se la lettura rientra nell'intervallo attivo

// Limita un valore numerico all'intervallo chiuso [lo, hi]
double clampVal(double v, double lo, double hi) {
    return std::max(lo, std::min(hi, v));
}

// Thread dedicato alla generazione continua dell'onda sinusoidale e all'invio a waveOut
void audioThreadFunc() {
    WAVEFORMATEX wfx{};
    wfx.wFormatTag = WAVE_FORMAT_PCM;                     // Formato audio PCM lineare non compresso
    wfx.nChannels = CHANNELS;
    wfx.nSamplesPerSec = SAMPLE_RATE;
    wfx.wBitsPerSample = BITS_PER_SAMPLE;
    wfx.nBlockAlign = (wfx.nChannels * wfx.wBitsPerSample) / 8; // Byte per singolo frame/campione
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign; // Byte al secondo

    HWAVEOUT hWaveOut = nullptr;
    // Apre il dispositivo audio predefinito di Windows
    MMRESULT mmRes = waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL);
    if (mmRes != MMSYSERR_NOERROR) {
        std::cerr << "[ERRORE] Impossibile aprire l'uscita audio Windows (codice " << mmRes << ").\n";
        g_running = false;
        return;
    }

    WAVEHDR headers[NUM_BUFFERS]{};          // Intestazioni dei buffer audio gestiti da waveOut
    short* buffers[NUM_BUFFERS]{};           // Array di campioni PCM a 16 bit per ciascun buffer

    // Alloca, prepara e accoda inizialmente tutti i buffer audio
    for (int i = 0; i < NUM_BUFFERS; ++i) {
        buffers[i] = new short[BUFFER_SAMPLES];
        ZeroMemory(&headers[i], sizeof(WAVEHDR));
        headers[i].lpData = reinterpret_cast<LPSTR>(buffers[i]);
        headers[i].dwBufferLength = BUFFER_SAMPLES * sizeof(short);
        waveOutPrepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
        waveOutWrite(hWaveOut, &headers[i], sizeof(WAVEHDR));
    }

    double phase = 0.0;                       // Fase corrente dell'oscillatore sinusoidale (in radianti)
    double currentGain = 0.0;                 // Guadagno effettivo interpolato campione per campione
    double currentFreq = 440.0;               // Frequenza effettiva interpolata campione per campione

    // Ciclo principale di sintesi audio in tempo reale
    while (g_running) {
        bool wroteAny = false;
        for (int i = 0; i < NUM_BUFFERS; ++i) {
            if (!g_running) {
                break;
            }
            // Elabora solo i buffer già riprodotti e restituiti dal driver audio (WHDR_DONE)
            if (!(headers[i].dwFlags & WHDR_DONE)) {
                continue;
            }

            double targetF = g_targetFreq.load();
            double targetG = g_targetGain.load();

            // Riempie il buffer campione per campione evitando discontinuità brusche (click/pop)
            for (int s = 0; s < BUFFER_SAMPLES; ++s) {
                currentFreq += (targetF - currentFreq) * AUDIO_SLEW;
                currentGain += (targetG - currentGain) * AUDIO_SLEW;

                double sampleVal = std::sin(phase) * currentGain * MASTER_VOLUME;
                sampleVal = clampVal(sampleVal, -1.0, 1.0);
                buffers[i][s] = static_cast<short>(sampleVal * 32767.0);

                // Avanza la fase in base alla frequenza istantanea e al sample rate
                phase += (2.0 * PI_CONST * currentFreq) / SAMPLE_RATE;
                if (phase >= 2.0 * PI_CONST) {
                    phase -= 2.0 * PI_CONST;
                }
            }

            // Reinvia il buffer appena riempito alla coda di riproduzione
            waveOutWrite(hWaveOut, &headers[i], sizeof(WAVEHDR));
            wroteAny = true;
        }

        // Breve pausa se nessun buffer era pronto per ridurre l'occupazione della CPU
        if (!wroteAny) {
            Sleep(2);
        }
    }

    // Arresta la riproduzione, rilascia i buffer e chiude il dispositivo audio
    waveOutReset(hWaveOut);
    for (int i = 0; i < NUM_BUFFERS; ++i) {
        waveOutUnprepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
        delete[] buffers[i];
    }
    waveOutClose(hWaveOut);
}

// Apre e configura la porta seriale Windows con i parametri di comunicazione specificati
HANDLE openSerialPort(const char* portName, DWORD baudRate) {
    std::string fullPortName = std::string("\\\\.\\") + portName; // Prefisso Win32 necessario anche per COM10+
    HANDLE hSerial = CreateFileA(
        fullPortName.c_str(),
        GENERIC_READ,
        0,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (hSerial == INVALID_HANDLE_VALUE) {
        return INVALID_HANDLE_VALUE;
    }

    DCB dcbSerialParams{};
    dcbSerialParams.DCBlength = sizeof(dcbSerialParams);
    if (!GetCommState(hSerial, &dcbSerialParams)) {
        CloseHandle(hSerial);
        return INVALID_HANDLE_VALUE;
    }

    // Configura framing seriale 8N1, baud rate e DTR abilitato
    dcbSerialParams.BaudRate = baudRate;
    dcbSerialParams.ByteSize = 8;
    dcbSerialParams.StopBits = ONESTOPBIT;
    dcbSerialParams.Parity = NOPARITY;
    dcbSerialParams.fDtrControl = DTR_CONTROL_ENABLE;

    if (!SetCommState(hSerial, &dcbSerialParams)) {
        CloseHandle(hSerial);
        return INVALID_HANDLE_VALUE;
    }

    // Imposta i timeout di lettura per non bloccare indefinitamente il thread principale
    COMMTIMEOUTS timeouts{};
    timeouts.ReadIntervalTimeout = 20;
    timeouts.ReadTotalTimeoutConstant = 20;
    timeouts.ReadTotalTimeoutMultiplier = 5;
    SetCommTimeouts(hSerial, &timeouts);

    // Pulisce eventuali residui nei buffer RX/TX della porta seriale
    PurgeComm(hSerial, PURGE_RXCLEAR | PURGE_TXCLEAR);
    return hSerial;
}

int main() {
    std::cout << "=== FIBER-SOUND SYNTH (SOLO SENSORE) ===\n";
    std::cout << "Premi INVIO nella console per fermare.\n";
    std::cout << "Apertura porta " << SERIAL_PORT_NAME << " a " << BAUD_RATE << " baud...\n";

    HANDLE hSerial = openSerialPort(SERIAL_PORT_NAME, BAUD_RATE);
    if (hSerial == INVALID_HANDLE_VALUE) {
        std::cerr << "[ERRORE] Impossibile aprire " << SERIAL_PORT_NAME
            << ". Controlla che Arduino IDE sia chiuso e la porta sia corretta.\n";
        return 1;
    }

    std::cout << "[OK] Connesso a " << SERIAL_PORT_NAME << ". Avvio audio...\n";

    // Avvia il thread audio in parallelo alla lettura seriale
    std::thread audioThread(audioThreadFunc);

    std::string lineBuffer;                   // Accumula i caratteri letti fino al terminatore di riga '\n'
    char readBuf[256];                        // Buffer temporaneo per le letture da ReadFile
    DWORD bytesRead = 0;
    double emaValue = 0.0;                    // Valore filtrato tramite media mobile esponenziale (EMA)
    bool emaInitialized = false;              // Indica se EMA è stato inizializzato con il primo campione
    ULONGLONG lastPrintTime = GetTickCount64(); // Timestamp dell'ultimo aggiornamento di log in console

    while (g_running) {
        // Controlla se l'utente ha premuto Invio nella console per arrestare il programma
        while (_kbhit()) {
            int ch = _getch();
            if (ch == '\r' || ch == '\n') {
                g_running = false;
                break;
            }
        }
        if (!g_running) {
            break;
        }

        // Legge i byte disponibili dalla porta seriale e li scompone in righe complete
        if (ReadFile(hSerial, readBuf, sizeof(readBuf) - 1, &bytesRead, nullptr) && bytesRead > 0) {
            readBuf[bytesRead] = '\0';
            lineBuffer += readBuf;

            size_t pos;
            while ((pos = lineBuffer.find('\n')) != std::string::npos) {
                std::string line = lineBuffer.substr(0, pos);
                lineBuffer.erase(0, pos + 1);

                // Rimuove eventuale carattere '\r' finale (stile CRLF)
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }

                try {
                    int raw = std::stoi(line);
                    g_lastRaw.store(raw);

                    // Aggiorna il filtro EMA sul valore analogico letto
                    if (!emaInitialized) {
                        emaValue = static_cast<double>(raw);
                        emaInitialized = true;
                    }
                    else {
                        emaValue = (EMA_ALPHA * static_cast<double>(raw)) + ((1.0 - EMA_ALPHA) * emaValue);
                    }

                    // Verifica se il segnale è nell'intervallo attivo o in silenzio
                    bool active = (emaValue >= SILENCE_LOW && emaValue <= SILENCE_HIGH);
                    g_isActive.store(active);

                    if (active) {
                        // Normalizza il valore del sensore in [0.0, 1.0] e lo mappa su [MIN_FREQ, MAX_FREQ]
                        double norm = (emaValue - SENSOR_MIN) / (SENSOR_MAX - SENSOR_MIN);
                        norm = clampVal(norm, 0.0, 1.0);
                        double freq = MIN_FREQ + norm * (MAX_FREQ - MIN_FREQ);
                        g_targetFreq.store(freq);
                        g_targetGain.store(1.0);
                    }
                    else {
                        g_targetGain.store(0.0);
                    }
                }
                catch (...) {
                    // Ignora eventuali righe incomplete o malformate sulla seriale
                }
            }
        }

        // Stampa lo stato telemetrico in console ogni 100 ms per non intasare l'output
        ULONGLONG now = GetTickCount64();
        if (now - lastPrintTime >= 100) {
            lastPrintTime = now;
            std::cout << (g_isActive.load() ? "[ATTIVO] " : "[SILENZIO] ")
                << "Raw: " << g_lastRaw.load()
                << " | EMA: " << static_cast<int>(emaValue)
                << " | Freq: " << static_cast<int>(g_targetFreq.load()) << " Hz\n";
        }
    }

    // Chiusura ordinata del thread audio e dell'handle della porta seriale
    g_running = false;
    if (audioThread.joinable()) {
        audioThread.join();
    }
    CloseHandle(hSerial);
    std::cout << "\n[OK] Programma fermato.\n";
    return 0;
}