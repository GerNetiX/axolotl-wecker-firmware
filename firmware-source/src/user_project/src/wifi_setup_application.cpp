#include "wifi_setup_application.h"
#include "navigation_controls.h"
#include <cstdio>
#include <cstring>
#include <algorithm>

namespace {
constexpr int networkListY=75, networkRowPitch=26, networkRowHeight=23;

void drawLock(BoardAdapter& board,int x,int y,uint16_t ink,uint16_t background) {
  board.roundedRectangle(x+2,y,7,8,3,ink);
  board.rectangle(x+4,y+2,3,5,background);
  board.roundedRectangle(x,y+6,11,8,2,ink);
  board.rectangle(x+5,y+9,1,3,background);
}

// The Unicode font uses up to two columns per glyph. Keep the full name for connecting.
void displaySsid(const char* source,char (&result)[36],unsigned columns) {
  const auto* bytes=reinterpret_cast<const unsigned char*>(source);
  size_t end=0, ellipsisAt=0;
  unsigned used=0;
  while(bytes[end]) {
    const unsigned width=bytes[end]<128 ? 1 : 2;
    if(used+width>columns) {
      std::snprintf(result,sizeof(result),"%.*s...",int(ellipsisAt),source);
      return;
    }
    used+=width;
    ++end;
    while((bytes[end]&0xc0)==0x80) ++end;
    if(used+3<=columns) ellipsisAt=end;
  }
  std::snprintf(result,sizeof(result),"%s",source);
}

bool hit(const TouchPoint& p, int x, int y, int w, int h) {
  return p.pressed && p.x >= x && p.x < x + w && p.y >= y && p.y < y + h;
}
void button(BoardAdapter& b, int x, int y, int w, int h, const char* label) {
  b.rectangle(x,y,w,h,BoardAdapter::brandBlue);
  b.unicodeText(label,x+5,y+(h-12)/2,BoardAdapter::white);
}
}
void WifiSetupApplication::scan() {
  if (scanning_) return;
  scanning_ = platform_.startScan();
  message_ = scanning_ ? "Suche WLAN-Netze ..." : "Suche gerade nicht moeglich. Erneut versuchen.";
  dirty_ = true;
}
void WifiSetupApplication::show() {
  hide(); view_ = View::networks; page_ = 0; menuRequested_ = false; wasPressed_ = true;
  nextStatusMs_ = 0; scan();
}
void WifiSetupApplication::hide() {
  WifiKeyboard::wipe(password_, sizeof(password_));
  WifiKeyboard::wipe(ssid_, sizeof(ssid_)); reveal_ = false; dirty_ = true;
}
void WifiSetupApplication::connect(uint64_t now) {
  if (!ssid_[0]) { message_ = "Bitte einen WLAN-Namen eingeben."; return; }
  const size_t length = std::strlen(password_);
  if (manual_) secure_=length != 0;
  if (secure_ && (length < 8 || length > 63)) { message_ = "Passwort zu kurz oder zu lang."; return; }
  if (!platform_.startConnect(ssid_, secure_ ? password_ : "")) {
    message_ = "Noch beschaeftigt. Bitte erneut versuchen."; return;
  }
  WifiKeyboard::wipe(password_, sizeof(password_)); reveal_ = false;
  view_ = View::connecting; connectStartedMs_ = now; connectSubmitted_ = false;
  message_ = "Speichern und verbinden ...";
}
void WifiSetupApplication::touch(const TouchPoint& p, uint64_t now) {
  if (NavigationControls::backContains(p)) {
    if (view_ == View::password || view_ == View::ssid) {
      hide(); view_ = View::networks;
    } else { hide(); menuRequested_ = true; }
    return;
  }
  if (view_ == View::networks) {
    if (hit(p,12,208,142,26)) { scan(); return; }
    if (hit(p,166,208,142,26)) { hide(); view_=View::ssid; manual_=true; keyboard_=WifiKeyboard::Page::lower; message_="WLAN-Name eingeben"; return; }
    if (hit(p,12,182,52,22) && page_) { --page_; return; }
    if (hit(p,72,182,52,22) && (page_+1)*4 < networks_.count) { ++page_; return; }
    for (size_t row=0; row<4; ++row) {
      const size_t i=page_*4+row;
      if (i<networks_.count && hit(p,12,networkListY+networkRowPitch*row,296,networkRowHeight)) {
        std::memcpy(ssid_,networks_.networks[i].ssid,sizeof(ssid_));
        manual_=false; secure_=networks_.networks[i].secure; view_=View::password;
        keyboard_=WifiKeyboard::Page::lower; message_=secure_?"Passwort eingeben":"Offenes WLAN - ohne Passwort";
        reveal_=false; WifiKeyboard::wipe(password_,sizeof(password_)); return;
      }
    }
    return;
  }
  if (view_ == View::connecting) return;
  if (view_ == View::result) {
    if (hit(p,12,110,296,40)) { view_=View::password; keyboard_=WifiKeyboard::Page::lower; message_="Passwort erneut eingeben"; }
    return;
  }
  if (view_ == View::password && hit(p,244,82,68,22)) { reveal_=!reveal_; revealUntilMs_=now+10000; return; }
  if (hit(p,4,208,40,28)) {
    keyboard_ = keyboard_ == WifiKeyboard::Page::lower ? WifiKeyboard::Page::upper : WifiKeyboard::Page::lower; return;
  }
  if (hit(p,48,208,46,28)) {
    keyboard_ = keyboard_ == WifiKeyboard::Page::symbols ? WifiKeyboard::Page::extra :
        keyboard_ == WifiKeyboard::Page::extra ? WifiKeyboard::Page::lower : WifiKeyboard::Page::symbols; return;
  }
  char* input = view_ == View::ssid ? ssid_ : password_;
  const size_t capacity = view_ == View::ssid ? sizeof(ssid_) : sizeof(password_);
  if (hit(p,164,208,46,28)) { WifiKeyboard::erase(input); return; }
  if (hit(p,214,208,102,28)) {
    if (view_ == View::ssid) {
      if (!ssid_[0]) message_="WLAN-Name fehlt.";
      else { view_=View::password; secure_=true; message_="Passwort, leer fuer offenes WLAN"; }
    } else {
      // Manual SSID can also be an open network; scanned secured networks cannot.
      connect(now);
    }
    return;
  }
  const char* key = nullptr;
  if (hit(p,98,208,62,28)) key=" ";
  for (size_t i=0;i<30;++i) if (hit(p,4+31*(i%10),108+32*(i/10),29,28)) key=WifiKeyboard::key(keyboard_,i);
  if (key && !WifiKeyboard::append(input,capacity,key)) message_="Eingabe ist zu lang.";
}
void WifiSetupApplication::tick(uint64_t now, const TouchPoint& p, bool visible) {
  if (platform_.takeScan(networks_)) {
    scanning_=false; page_=0;
    if (view_==View::networks) message_=networks_.success ? (networks_.count?"WLAN auswaehlen":"Keine Netze gefunden. Erneut suchen.") : "WLAN-Suche fehlgeschlagen. Erneut suchen.";
    dirty_=true;
  }
  WifiConnectResult result;
  if (platform_.takeConnect(result)) {
    connectSubmitted_ = result == WifiConnectResult::savedAndStarted;
    if (view_ == View::connecting) {
      if (!connectSubmitted_) { view_=View::result; message_=result==WifiConnectResult::saveFailed?"Speichern fehlgeschlagen.":"Verbindung konnte nicht starten."; }
      else message_="Verbinde mit WLAN ...";
    }
    dirty_=true;
  }
  if (!visible) { wasPressed_=p.pressed; return; }
  if (reveal_ && now>=revealUntilMs_) { reveal_=false; dirty_=true; }
  if (view_==View::connecting && connectSubmitted_) {
    const auto state=platform_.connection();
    if (state.connected) { view_=View::networks; message_="Verbunden. Uhrzeit wird synchronisiert."; dirty_=true; }
    else if (now-connectStartedMs_>=20000) { view_=View::result; message_="Keine Verbindung. Passwort pruefen."; dirty_=true; }
  }
  if (p.pressed && !wasPressed_) { touch(p,now); dirty_=true; }
  wasPressed_=p.pressed;
  if (now>=nextStatusMs_) { nextStatusMs_=now+1000; dirty_=true; }
  if (dirty_) { render(); dirty_=false; }
}
void WifiSetupApplication::render() {
  board_.clear(BoardAdapter::brandNavy); board_.titleBar(BoardAdapter::brandBlue);
  board_.text("WLAN",12,8,BoardAdapter::white,2); NavigationControls::drawBack(board_);
  char line[96]{};
  const auto state=platform_.connection();
  if (view_==View::networks) {
    if(state.connected) {
      board_.text("Verbunden:",12,41,BoardAdapter::brandAccent,1);
      char name[36];
      displaySsid(state.ssid[0] ? state.ssid : "Netzname nicht verfuegbar",name,35);
      board_.unicodeText(name,78,38,BoardAdapter::white);
      if(state.rssi>-127)
        std::snprintf(line,sizeof(line),"IP: %s   Signal: %d dBm",state.address,state.rssi);
      else std::snprintf(line,sizeof(line),"IP: %s",state.address);
      board_.text(line,12,52,BoardAdapter::white,1);
    } else {
      board_.text(state.connecting ? "WLAN verbindet ..." : "WLAN nicht verbunden",
                  12,42,BoardAdapter::brandAccent,1);
    }
    board_.text(message_,12,64,BoardAdapter::brandAccent,1);
    for(size_t row=0;row<4;++row) {
      const size_t i=page_*4+row; if(i>=networks_.count) break;
      const auto& network=networks_.networks[i];
      const bool current=state.connected && state.ssid[0] && std::strcmp(state.ssid,network.ssid)==0;
      const int y=networkListY+networkRowPitch*row;
      const uint16_t background=current ? BoardAdapter::brandAccent : BoardAdapter::brandBlue;
      const uint16_t ink=current ? BoardAdapter::background : BoardAdapter::white;
      board_.roundedRectangle(12,y,296,networkRowHeight,4,background);
      if(current) {
        board_.line(18,y+12,21,y+15,ink);
        board_.line(21,y+15,27,y+7,ink);
      }
      char name[36];
      displaySsid(network.ssid,name,33);
      board_.unicodeText(name,32,y+5,ink);
      const int signal=current && state.rssi>-127 ? state.rssi : network.rssi;
      std::snprintf(line,sizeof(line),"%d dBm",signal);
      board_.text(line,240,y+8,ink,1);
      if(network.secure) drawLock(board_,291,y+4,ink,background);
    }
    button(board_,12,182,52,22,"<"); button(board_,72,182,52,22,">");
    std::snprintf(line,sizeof(line),"Seite %u/%u%s",static_cast<unsigned>(page_+1),static_cast<unsigned>(std::max<size_t>(1,(networks_.count+3)/4)),networks_.truncated?" +":"");
    board_.text(line,130,190,BoardAdapter::white,1);
    button(board_,12,208,142,26,"Neu suchen"); button(board_,166,208,142,26,"SSID eingeben");
  } else if (view_==View::connecting || view_==View::result) {
    board_.unicodeText(ssid_,12,42,BoardAdapter::white);
    board_.text(message_,12,78,BoardAdapter::brandAccent,1);
    if (view_==View::result) button(board_,12,110,296,40,"Erneut eingeben");
    else board_.text("Du kannst zurueck ins Spielemenue.",12,110,BoardAdapter::white,1);
  } else {
    if (view_==View::password) board_.unicodeText(ssid_,12,36,BoardAdapter::brandAccent);
    else board_.text("WLAN-Name",12,36,BoardAdapter::brandAccent,1);
    board_.rectangle(8,52,304,28,BoardAdapter::black);
    if (view_==View::ssid || reveal_) WifiKeyboard::tail(view_==View::ssid?ssid_:password_,40,line,sizeof(line));
    else { const size_t n=std::min<size_t>(40,WifiKeyboard::characters(password_)); std::memset(line,'*',n); line[n]=0; }
    board_.unicodeText(line,12,59,BoardAdapter::white);
    WifiKeyboard::wipe(line,sizeof(line));
    std::snprintf(line,sizeof(line),"%.38s",message_); board_.text(line,8,88,BoardAdapter::white,1);
    if(view_==View::password) button(board_,244,82,68,22,reveal_?"Verbergen":"Zeigen");
    for(size_t i=0;i<30;++i) button(board_,4+31*(i%10),108+32*(i/10),29,28,WifiKeyboard::key(keyboard_,i));
    button(board_,4,208,40,28,keyboard_==WifiKeyboard::Page::lower?"ABC":"abc");
    button(board_,48,208,46,28,keyboard_==WifiKeyboard::Page::symbols?"#+=":keyboard_==WifiKeyboard::Page::extra?"abc":"123");
    button(board_,98,208,62,28,"Leer"); button(board_,164,208,46,28,"<-");
    button(board_,214,208,102,28,view_==View::ssid?"Weiter":"Verbinden");
  }
  board_.present();
}
