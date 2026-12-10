\# Fiber-Sound



Sintetizzatore musicale ottico-digitale ispirato al Theremin, progettato e realizzato come progetto di tesi per il Corso di Laurea in Ingegneria Informatica (Università Mercatorum).



\*\*Autore:\*\* Luca Consiglio (`lucasct30`)  

\*\*Relatore:\*\* Prof. Mauro Bellone  

\*\*Repository ufficiale:\*\* `acs-vlab-um/Fiber-Sound`



\---



\## Descrizione del progetto



\*\*Fiber-Sound\*\* sostituisce il tradizionale rilevamento capacitivo a radiofrequenza del Theremin classico con un canale ottico schermato. La variazione di intensità di un fascio luminoso viene rilevata da una fotoresistenza, acquisita in forma digitale tramite microcontrollore e convertita in tempo reale in un flusso audio continuo su PC tramite un motore di sintesi sviluppato in C++.



\### Architettura del sistema

1\. \*\*Stadio ottico-analogico:\*\* sorgente luminosa convogliata lungo una guaina scura schermante verso il modulo sensore \*\*KY-018\*\* (fotoresistenza LDR in configurazione a partitore resistivo) per isolare la lettura dalla luce ambientale diffusa.

2\. \*\*Acquisizione e trasmissione seriale:\*\* scheda \*\*Arduino UNO R4 WiFi\*\* con convertitore ADC configurato a \*\*12 bit\*\* (`0–4095`) sul pin analogico `A0` e invio dei campioni su porta seriale a \*\*115200 baud\*\*.

3\. \*\*Motore DSP e sintesi audio (Host C++):\*\* applicazione desktop (`FiberSoundSynth.cpp`) su Windows con gestione multithread, filtraggio esponenziale a media mobile (`EMA`), interpolazione continua di frequenza e guadagno (`AUDIO\_SLEW`) e riproduzione PCM a \*\*44100 Hz\*\* tramite API `waveOut` su coda circolare di buffer.



\---



\## Componenti hardware



\* 1x Scheda \*\*Arduino UNO R4 WiFi\*\*

\* 1x Modulo sensore fotoresistenza \*\*KY-018\*\* (LDR)

\* 1x Sorgente luminosa e guaina scura schermante per il percorso ottico

\* Breadboard, cavetti jumper e cavo USB di collegamento al PC



\---



\## Struttura del repository



\* `Arduino/` \*(o file `.ino`)\* – Firmware per Arduino UNO R4 WiFi (lettura ADC a 12 bit su `A0` e trasmissione seriale a 115200 baud).

\* `FiberSoundSynth.cpp` – Applicazione host in C++ per acquisizione seriale, filtraggio numerico e sintesi audio PCM in tempo reale tramite `winmm` (`waveOut`).

\* `README.md` – Documentazione introduttiva e istruzioni d'uso del prototipo.



\---



\## Configurazione e avvio



\### 1. Lato Microcontrollore (Arduino UNO R4 WiFi)

1\. Collegare il modulo `KY-018` alla scheda (`VCC` a `5V`, `GND` a `GND`, uscita segnale `S` al pin analogico `A0`).

2\. Aprire lo sketch nell'IDE di Arduino, selezionare la scheda \*\*Arduino UNO R4 WiFi\*\* e la relativa porta `COM`.

3\. Caricare il firmware sulla scheda (baud rate impostato a `115200`).



\### 2. Lato Host Windows (Motore Audio C++)

1\. Verificare nel codice (`FiberSoundSynth.cpp`) che il nome della porta seriale corrisponda a quello assegnato ad Arduino (es. `COM5`).

2\. Compilare il sorgente in \*\*Visual Studio 2022\*\* (o tramite compilatore MSVC/MinGW assicurandosi di collegare la libreria di sistema `winmm.lib`).

3\. Avviare l'eseguibile con la scheda collegata via USB e modulare il fascio luminoso per controllare l'altezza sonora.



\---



\## Sviluppi futuri



\* Aggiunta di un controllo dedicato per il volume tramite potenziometro su secondo ingresso analogico (`A1`).

\* Introduzione di forme d'onda selezionabili, inviluppi ed effetti DSP aggiuntivi.

\* Calibrazione automatica delle soglie di luminosità all'avvio e integrazione in un contenitore schermato dedicato.

