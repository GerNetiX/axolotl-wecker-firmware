#pragma once

#include <cstddef>

// Projekt-Nachrichtenkanal: schmale, bidirektionale Schnittstelle fuer kleine
// JSON-Nachrichten zwischen Projektcode und einem serverseitigen Vermittler
// (erster Nutzer: Nexi Haus-Intercom, docs/nexi-household-intercom.md).
// Die Basissoftware besitzt Broker, Topicwurzel und Geraeteidentitaet:
//   Eingang  gernetix/devices/<id>/project/inbox   (Projektstufe der Device-ACL)
//   Ausgang  gernetix/devices/<id>/project/outbox  (Projektstufe der Device-ACL)
// Der Kanal ist nur aktiv, wenn der Build GERNETIX_PROJECT_MESSAGES_ENABLED=1
// setzt. Nachrichten sind auf GERNETIX_PROJECT_MESSAGE_MAX_BYTES begrenzt;
// eingehende Nachrichten warten in einer kleinen festen Warteschlange und
// werden bei Ueberlauf verworfen, niemals dynamisch gepuffert.
constexpr size_t GERNETIX_PROJECT_MESSAGE_MAX_BYTES = 512;
constexpr size_t GERNETIX_PROJECT_MESSAGE_QUEUE_DEPTH = 4;

// true, solange der MQTT-Client verbunden ist und der Kanal aktiviert wurde.
bool projectMessageChannelReady();
// Sendet genau eine Nachricht auf den Ausgangskanal (QoS 1). false, wenn der
// Kanal nicht bereit ist oder die Nachricht die Groessengrenze ueberschreitet.
bool projectMessageSend(const char *payload, size_t length);
// Holt die aelteste wartende Nachricht (nullterminiert) ab. false, wenn keine
// wartet oder der Zielpuffer zu klein ist.
bool projectMessageReceive(char *target, size_t targetSize, size_t *length);
// Vom MQTT-Modul aufgerufen: reiht eine vollstaendig empfangene Nachricht ein.
bool projectMessageEnqueue(const char *payload, size_t length);
// Haengt "project_messages":{...} fuer das Status-JSON an.
size_t writeProjectMessageStatusJson(char *target, size_t targetSize);
