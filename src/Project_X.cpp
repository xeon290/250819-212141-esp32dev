/*
Questo software ha la funzione di automatizzare l'accensione e lo spegnimento di un'elettropompa in base al livello dell'acqua rilevato tramite due sensori digitali (massimo e minimo). 

Include:

  •	Connessione Wi-Fi per controllo remoto
  •	 Display OLED (SSD1306) per mostrare ora, data, stato pompa e IP
  •	Web server per monitoraggio e controllo manuale
  •	 Invio di messaggi WhatsApp tramite CallMeBot all'attivazione della pompa
  •	 Gestione automatica dell'ora legale tramite configTzTime()
  •	Visualizzare lo stato della pompa
  •	Cambiare modalità (automatica / manuale)
  •	Accendere o spegnere la pompa (solo in manuale)

  Note: Bisogna impopstare: SSID, Password,NUMERO DI TELEFONO E APIKEY  (XXXXXX)

  Author: Nemanja Cvetkovic
  Data: 26/07/2025
 */
#include <WiFi.h>// Libreria per connettersi alla rete Wi-Fi
#include <WebServer.h>// Libreria per creare un server web
#include <HTTPClient.h>// Libreria per fare richieste HTTP (per WhatsApp)
#include <Wire.h>// Libreria I2C per il display OLED
#include <Adafruit_GFX.h>// Libreria grafica base per display
#include <Adafruit_SSD1306.h>// Libreria specifica per display OLED SSD1306
#include <time.h>// Libreria per gestire data e ora via NTP
#include <Arduino.h>

// Inserire qui il nome della rete Wi-Fi e la password
const char* ssid = "xxxxxxxxxxx";
const char* password = "xxxxxxxxx";
// Numero WhatsApp per ricevere notifiche (con prefisso internazionale senza +)
const String telefono = "xxxxxxxxxx";
// API Key fornita da CallMeBot per inviare messaggi WhatsApp
const String apiKey = "xxxxxxxxxxx";

// Definizione dimensioni display OLED
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
// Definizione dimensioni display OLED
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);


// Pin collegati ai sensori e al relè della pompa
const int sensoreMaxPin = 23;
const int sensoreMinPin = 22;
const int relePompaPin = 19;

const char* ntpServer = "pool.ntp.org";
// Configurazione automatica ora solare/legale per l'Italia
const char* timeZone = "CET-1CEST,M3.5.0,M10.5.0/3";

    // Spegne la pompa quando il livello scende sotto il minimo
bool pompaAttiva = false;
bool autoMode = true;
bool messaggioInviato = false;
      void aggiornaDisplay(); // aggiorna display al momento dello spegnimento

// Crea il web server sulla porta 80
WebServer server(80);

// Codifica una stringa in formato URL (per invio WhatsApp)
String urlencode(String str) {
  String encoded = "";
  for (size_t i = 0; i < str.length(); i++) {
    char c = str.charAt(i);
    if (isalnum(c)) {
      encoded += c;
    } else {
      encoded += '%';
      encoded += "0123456789ABCDEF"[c >> 4];
      encoded += "0123456789ABCDEF"[c & 15];
    }
  }
  return encoded;
}

// Costruisce e invia una richiesta HTTP per notificare via WhatsApp
void inviaWhatsApp(String testo) {
// Numero WhatsApp per ricevere notifiche (con prefisso internazionale senza +)
  String url = "https://api.callmebot.com/whatsapp.php?phone=" + telefono +
               "&text=" + urlencode(testo) +
// API Key fornita da CallMeBot per inviare messaggi WhatsApp
               "&apikey=" + apiKey;
  HTTPClient http;
  http.begin(url);
  http.GET();
  http.end();
}

// Pagina principale visibile da browser per controllare lo stato
void handleRoot() {
  String page = "<html><head><title>Controllo Pompa</title></head><body>";
  page += "<h1>Stato Elettropompa</h1>";
  page += "<p><b>Pompa:</b> " + String(pompaAttiva ? "ATTIVA" : "SPENTA") + "</p>";
  page += "<p><b>Modalità:</b> " + String(autoMode ? "Automatica" : "Manuale") + "</p>";
  page += "<form action='/toggle' method='get'><button type='submit'>Attivazione Pompa</button></form>";
  page += "<form action='/modo' method='get'><button type='submit'>Cambia Modalità</button></form>";
  page += "</body></html>";
  server.send(200, "text/html", page);
}

// Permette di attivare/disattivare manualmente la pompa
void handleToggle() {
  if (!autoMode) {
    pompaAttiva = !pompaAttiva;
    digitalWrite(relePompaPin, pompaAttiva ? HIGH : LOW);
  }
  server.sendHeader("Location", "/");
  server.send(303);
}

// Permette di cambiare modalità tra automatica e manuale
void handleModo() {
  autoMode = !autoMode;
  server.sendHeader("Location", "/");
  server.send(303);
}

// Aggiorna le informazioni mostrate sul display OLED (pompa, ora, data)
void aggiornaDisplay() {
  Serial.print("[DISPLAY] Stato pompa: ");
  Serial.println(pompaAttiva);
  struct tm timeinfo;
  getLocalTime(&timeinfo);

  char ora[10], data[16];
  strftime(ora, sizeof(ora), "%H:%M:%S", &timeinfo);
  strftime(data, sizeof(data), "%d/%m/%Y", &timeinfo);

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(0, 0);
  display.print("Pompa:");
  display.setCursor(0, 18);
  display.println(pompaAttiva ? "ATTIVA" : "SPENTA");

  display.setTextSize(1);
  display.setCursor(0, 38);
  display.print("Ora: ");
  display.println(ora);

  display.setCursor(0, 50);
  display.print("Data: ");
  display.println(data);

  display.display();
}


// Funzione di inizializzazione: Wi-Fi, display, orario, web server
void setup() {
  Serial.begin(115200);
  pinMode(sensoreMaxPin, INPUT_PULLUP);
  pinMode(sensoreMinPin, INPUT_PULLUP);
  pinMode(relePompaPin, OUTPUT);
  digitalWrite(relePompaPin, LOW);

  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(10, 20);
  display.println("Project X");
  display.setCursor(0, 35);
  display.println("Nemanja Cvetkovic");
  display.display();
  delay(3000);

  WiFi.begin(ssid, password);
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("Connessione Wi-Fi...");
  display.display();

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  display.clearDisplay();
  display.setCursor(0, 0);
  display.setTextSize(1);
  display.println("Wi-Fi connesso!");
  display.print("IP: ");
  display.println(WiFi.localIP());
  display.display();
  delay(3000);

  configTzTime(timeZone, ntpServer);

  server.on("/", handleRoot);
  server.on("/toggle", handleToggle);
  server.on("/modo", handleModo);
  server.begin();
}

// Ciclo principale: logica automatica di accensione/spegnimento pompa
void loop() {
  server.handleClient();

  // Se il sensore massimo è attivo (acqua alta)
  bool livelloMax = digitalRead(sensoreMaxPin) == LOW;
  // Se il sensore minimo è attivo (acqua bassa)
  bool livelloMin = digitalRead(sensoreMinPin) == LOW;

  if (autoMode) {
  Serial.print("Sensore MIN (raw): ");
  Serial.println(digitalRead(sensoreMinPin));
  Serial.print("Sensore MAX (raw): ");
  Serial.println(digitalRead(sensoreMaxPin));
  Serial.print("livelloMin: ");
  Serial.println(livelloMin);
  Serial.print("livelloMax: ");
  Serial.println(livelloMax);
  Serial.print("pompaAttiva: ");
  Serial.println(pompaAttiva);

    if (livelloMax && !pompaAttiva) {
    // Attiva la pompa e invia messaggio WhatsApp se non già fatto
      pompaAttiva = true;
      digitalWrite(relePompaPin, HIGH);
      if (!messaggioInviato) {
        inviaWhatsApp("⚠️ Elettropompa ATTIVATA: livello massimo raggiunto.");
        messaggioInviato = true;
      }
      aggiornaDisplay(); //aggiorna display
    } else if (livelloMin && pompaAttiva) {
    // Spegne la pompa quando il livello scende sotto il minimo
      pompaAttiva = false;
      digitalWrite(relePompaPin, LOW);
      messaggioInviato = false;
      aggiornaDisplay(); // aggiorna display al momento dello spegnimento
      aggiornaDisplay(); //forza aggiornamento display
    }
  }

  aggiornaDisplay();
  delay(1000);
}
