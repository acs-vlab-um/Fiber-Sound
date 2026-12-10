// Pin analogico collegato all'uscita del sensore ottico
const int SENSOR_PIN = A0;

void setup() {
  // Avvia la comunicazione seriale via USB a 115200 bit/s verso il PC
  Serial.begin(115200);

  // Imposta la risoluzione del convertitore analogico-digitale (ADC) a 12 bit (valori da 0 a 4095)
  analogReadResolution(12);
}

void loop() {
  // Legge il valore analogico del sensore ottico sul pin A0
  int sensorValue = analogRead(SENSOR_PIN);

  // Trasmette il valore numerico sulla porta seriale seguito da fine riga
  Serial.println(sensorValue);

  // Attende 10 ms tra una lettura e la successiva per un campionamento continuo e rapido
  delay(10);
}