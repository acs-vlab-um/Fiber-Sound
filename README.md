# Fiber-Sound

Sintetizzatore musicale ottico-digitale ispirato al Theremin, progettato e realizzato come progetto di tesi per il Corso di Laurea in Ingegneria Informatica (Università Mercatorum).

**Autore:** Luca Consiglio (`lucasct30`)  
**Relatore:** Prof. Mauro Bellone  
**Repository ufficiale:** `acs-vlab-um/Fiber-Sound`

---

## Descrizione del progetto

**Fiber-Sound** sostituisce il tradizionale rilevamento capacitivo a radiofrequenza del Theremin classico con un canale ottico schermato. La variazione di intensità di un fascio luminoso viene rilevata da una fotoresistenza, acquisita in forma digitale tramite microcontrollore e convertita in tempo reale in un flusso audio continuo su PC tramite un motore di sintesi sviluppato in C++.

### Architettura del sistema

1. **Stadio ottico-analogico:** sorgente luminosa convogliata lungo una guaina scura schermante verso il modulo sensore **KY-018** (fotoresistenza LDR in configurazione a partitore resistivo) per isolare la lettura dalla luce ambientale diffusa.
2. **Acquisizione e trasmissione seriale:** scheda **Arduino UNO R4 WiFi** con convertitore ADC configurato a **12 bit** (valori compresi tra `0` e `4095`), campionamento periodico ogni **5 ms** e invio dei dati su porta seriale USB a **115200 baud**.
3. **Motore di sintesi audio (PC):** applicazione console multithread in **C++** per Windows (`FiberSoundSynth`) con filtro passa-basso esponenziale (**EMA**), mappatura lineare della frequenza e generazione continua dell'onda sinusoidale tramite API **Windows Multimedia (`winmm`)** con doppio buffering.

---

## Struttura del repository

* `FiberSoundSynth.ino/` — Sketch firmware per Arduino UNO R4 WiFi (configurazione ADC a 12 bit e trasmissione seriale).
* `FiberSoundSynth/` — Soluzione e codice sorgente C++ (`FiberSoundSynth.cpp`) del sintetizzatore audio real-time per Windows.

---

## Requisiti e utilizzo

### Hardware
* Arduino UNO R4 WiFi
* Modulo fotoresistenza KY-018 (collegato al pin analogico `A0`)
* Sorgente luminosa e guida ottica schermata

### Software
* **Arduino IDE** (per caricare `FiberSoundSynth.ino.ino` sulla scheda)
* **Visual Studio 2022** su Windows (per compilare ed eseguire `FiberSoundSynth.sln`)

### Avvio rapido
1. Caricare lo sketch `FiberSoundSynth.ino.ino` su **Arduino UNO R4 WiFi** e verificare la porta COM assegnata dal sistema (es. `COM3`).
2. Aprire `FiberSoundSynth/FiberSoundSynth.sln` in **Visual Studio 2022**, verificare il nome della porta seriale nel sorgente C++ se diverso da quello predefinito, quindi compilare ed eseguire in modalità **Release** o **Debug** (`x64`).
3. Modulare il fascio luminoso lungo il canale ottico per controllare in tempo reale la frequenza sonora generata.
