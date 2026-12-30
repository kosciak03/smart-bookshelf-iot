/**
 * @file setup_portal.cpp
 * @brief Implementation of @ref SetupPortal.
 */
#include "setup_portal.h"

#include <WiFi.h>

#include "config.h"
#include "settings_store.h"

namespace {

/** @brief Address of the shelf in its own network. */
const IPAddress kApAddress(192, 168, 4, 1);
/** @brief Delay between the "saved" page and the restart, so the phone receives the page. */
constexpr uint32_t kRestartDelayMs = 1500;

/** @brief Start of the page: mobile viewport, minimal styling, large touch targets. */
const char kPageHead[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Smart Bookshelf setup</title>
<style>body{font-family:system-ui,sans-serif;margin:0;padding:16px;background:#f4f3f1;color:#2b2b2b}
main{max-width:420px;margin:auto}h1{font-size:1.4em}fieldset{border:1px solid #ccc;border-radius:8px;margin:0 0 16px;padding:12px}
label{display:block;margin:8px 0 4px;font-size:.9em}input{box-sizing:border-box;width:100%;min-height:44px;padding:8px;font-size:1em;border:1px solid #bbb;border-radius:6px}
input[type=checkbox]{width:auto;min-height:0;margin-right:8px}button{width:100%;min-height:48px;font-size:1em;border:0;border-radius:6px;background:#3d4249;color:#fff}
.err{background:#fde2e1;padding:10px;border-radius:6px}.hint{font-size:.8em;color:#666}</style></head><body><main>
<h1>Smart Bookshelf setup</h1>)HTML";

/**
 * @brief URLs phones and laptops request to detect a captive portal (Android, Apple, Windows, Firefox).
 *
 * They get the redirect to the form like any unknown URL, but registering
 * them keeps the web server from logging each one as an error.
 */
const char* const kProbePaths[] = {"/generate_204", "/gen_204",       "/hotspot-detect.html", "/library/test/success.html",
                                   "/connecttest.txt", "/ncsi.txt",   "/redirect",            "/canonical.html",
                                   "/success.txt"};

/** @brief End of the page. */
const char kPageTail[] PROGMEM = "</main></body></html>";

/** @brief User-facing message for a validation error. */
const char* errorMessage(shelf::SettingsError error) {
  switch (error) {
    case shelf::SettingsError::WifiSsid:
      return "Enter the Wi-Fi network name (up to 32 characters).";
    case shelf::SettingsError::WifiPassword:
      return "The Wi-Fi password must have 8-63 characters, or tick \"open network\".";
    case shelf::SettingsError::MqttHost:
      return "Enter the server address: an IP address or host name (letters, digits, dots, hyphens).";
    case shelf::SettingsError::MqttPort:
      return "The broker port must be a number from 1 to 65535.";
    case shelf::SettingsError::DevicePassword:
      return "The device password must have 8-63 characters.";
    case shelf::SettingsError::None:
      break;
  }
  return nullptr;
}

/** @brief Appends @p value HTML-escaped. */
void appendEscaped(String& html, const char* value) {
  char escaped[400];
  shelf::htmlEscape(value, escaped, sizeof(escaped));
  html += escaped;
}

/** @brief Appends a text input. */
void appendInput(String& html, const char* label, const char* name, const char* value, const char* extra) {
  html += "<label for=\"";
  html += name;
  html += "\">";
  html += label;
  html += "</label><input id=\"";
  html += name;
  html += "\" name=\"";
  html += name;
  html += "\" value=\"";
  appendEscaped(html, value);
  html += "\" ";
  html += extra;
  html += '>';
}

/** @brief Appends a password input; the stored value is never sent, a blank field keeps it. */
void appendPassword(String& html, const char* label, const char* name, bool isSet, size_t maxLength) {
  html += "<label for=\"";
  html += name;
  html += "\">";
  html += label;
  html += "</label><input type=\"password\" autocomplete=\"new-password\" id=\"";
  html += name;
  html += "\" name=\"";
  html += name;
  html += "\" maxlength=\"";
  html += static_cast<unsigned>(maxLength);
  html += "\" placeholder=\"";
  html += isSet ? "saved - leave blank to keep" : "not set";
  html += "\">";
}

}  // namespace

void SetupPortal::begin(const shelf::NetworkSettings& current, bool closeWhenIdle) {
  settings_ = current;
  closeWhenIdle_ = closeWhenIdle;
  snprintf(apName_, sizeof(apName_), "SmartShelf-%u", static_cast<unsigned>(config::kShelfNumber));

  WiFi.mode(WIFI_AP_STA);  // STA stays on for the network scan.
  WiFi.softAPConfig(kApAddress, kApAddress, IPAddress(255, 255, 255, 0));
  WiFi.softAP(apName_, settings_.devicePassword);
  WiFi.scanNetworks(true);  // Async; the list is ready a few seconds later.

  dns_.start(53, "*", kApAddress);
  server_.on("/", HTTP_GET, [this] { handleForm(); });
  server_.on("/save", HTTP_POST, [this] { handleSave(); });
  for (const char* path : kProbePaths) server_.on(path, [this] { handleRedirect(); });
  server_.on("/favicon.ico", [this] { server_.send(204); });
  server_.onNotFound([this] { handleRedirect(); });
  server_.begin();

  active_ = true;
  lastRequestMs_ = millis();
  Serial.printf("[setup] portal open: join Wi-Fi \"%s\" (device password) and open http://%s\n", apName_,
                kApAddress.toString().c_str());
}

void SetupPortal::tick(uint32_t nowMs) {
  if (!active_) return;
  dns_.processNextRequest();
  server_.handleClient();

  if (restartPending_ && static_cast<int32_t>(nowMs - restartAtMs_) >= 0) {
    Serial.println("[setup] restarting with the new settings");
    Serial.flush();
    ESP.restart();
  }
  if (closeWhenIdle_ && !restartPending_ && nowMs - lastRequestMs_ >= config::kSetupIdleTimeoutMs) {
    Serial.println("[setup] no activity, restarting with the saved settings");
    Serial.flush();
    ESP.restart();
  }
}

void SetupPortal::handleForm() {
  lastRequestMs_ = millis();
  if (server_.hasArg("scan")) WiFi.scanNetworks(true);
  sendForm(settings_, nullptr, 200);
}

void SetupPortal::handleSave() {
  lastRequestMs_ = millis();
  shelf::NetworkSettings form = settings_;
  bool fits = shelf::copySetting(form.wifiSsid, sizeof(form.wifiSsid), server_.arg("ssid").c_str());
  fits = fits && shelf::copySetting(form.mqttHost, sizeof(form.mqttHost), server_.arg("host").c_str());
  fits = fits && shelf::copySetting(form.mqttUser, sizeof(form.mqttUser), server_.arg("user").c_str());

  if (server_.hasArg("open")) {
    form.wifiPassword[0] = '\0';
  } else if (server_.arg("wifipass").length() > 0) {
    fits = fits && shelf::copySetting(form.wifiPassword, sizeof(form.wifiPassword), server_.arg("wifipass").c_str());
  }
  if (form.mqttUser[0] == '\0') {
    form.mqttPassword[0] = '\0';
  } else if (server_.arg("mqttpass").length() > 0) {
    fits = fits && shelf::copySetting(form.mqttPassword, sizeof(form.mqttPassword), server_.arg("mqttpass").c_str());
  }
  if (server_.arg("devpass").length() > 0) {
    fits = fits && shelf::copySetting(form.devicePassword, sizeof(form.devicePassword), server_.arg("devpass").c_str());
  }

  uint16_t port = 0;
  shelf::SettingsError error = shelf::SettingsError::None;
  if (!shelf::parsePort(server_.arg("port").c_str(), &port)) {
    error = shelf::SettingsError::MqttPort;
  } else {
    form.mqttPort = port;
    error = shelf::validateSettings(form);
  }
  if (!fits) {
    sendForm(form, "One of the values is too long.", 400);
    return;
  }
  if (error != shelf::SettingsError::None) {
    sendForm(form, errorMessage(error), 400);
    return;
  }
  if (!settings_store::save(form)) {
    sendForm(form, "Could not write the settings to the flash memory. Try again.", 500);
    return;
  }

  settings_ = form;
  String html = FPSTR(kPageHead);
  html += "<p>Saved. The shelf restarts and connects to <b>";
  appendEscaped(html, form.wifiSsid);
  html += "</b>; this network will disappear.</p><p class=\"hint\">If the shelf cannot connect within a minute, "
          "the setup network comes back so you can correct the settings.</p>";
  html += FPSTR(kPageTail);
  server_.send(200, "text/html", html);
  Serial.printf("[setup] settings saved (Wi-Fi \"%s\", broker %s:%u)\n", form.wifiSsid, form.mqttHost,
                static_cast<unsigned>(form.mqttPort));
  restartPending_ = true;
  restartAtMs_ = millis() + kRestartDelayMs;
}

void SetupPortal::handleRedirect() {
  lastRequestMs_ = millis();
  server_.sendHeader("Location", String("http://") + kApAddress.toString() + "/", true);
  server_.send(302, "text/plain", "");
}

void SetupPortal::sendForm(const shelf::NetworkSettings& form, const char* error, int status) {
  String html;
  html.reserve(4096);
  html += FPSTR(kPageHead);
  if (error != nullptr) {
    html += "<p class=\"err\">";
    html += error;
    html += "</p>";
  }

  html += "<p class=\"hint\">Turn off mobile data on the phone until the settings are saved: this network has no "
          "internet, so the phone may otherwise send the form over mobile data and the page keeps loading.</p>";
  html += "<form method=\"post\" action=\"/save\"><fieldset><legend>Wi-Fi</legend>";
  appendInput(html, "Network name (2.4 GHz)", "ssid", form.wifiSsid, "list=\"networks\" maxlength=\"32\" required autocapitalize=\"off\"");
  html += "<datalist id=\"networks\">";
  const int found = WiFi.scanComplete();
  for (int i = 0; i < found; ++i) {
    html += "<option value=\"";
    appendEscaped(html, WiFi.SSID(i).c_str());
    html += "\">";
  }
  html += "</datalist><p class=\"hint\">";
  html += found >= 0 ? String(found) + " networks found. " : String("Scanning... ");
  html += "<a href=\"/?scan=1\">Scan again</a></p>";
  appendPassword(html, "Password", "wifipass", form.wifiPassword[0] != '\0', 63);
  html += "<label><input type=\"checkbox\" name=\"open\">Open network (no password)</label></fieldset>";

  html += "<fieldset><legend>Server (MQTT broker)</legend>";
  appendInput(html, "Address of the computer running the server", "host", form.mqttHost,
              "maxlength=\"64\" required autocapitalize=\"off\" placeholder=\"192.168.1.10\"");
  appendInput(html, "Port", "port", String(form.mqttPort).c_str(), "inputmode=\"numeric\" maxlength=\"5\" required");
  appendInput(html, "User (optional)", "user", form.mqttUser, "maxlength=\"32\" autocapitalize=\"off\"");
  appendPassword(html, "Password", "mqttpass", form.mqttPassword[0] != '\0', 64);
  html += "</fieldset>";

  html += "<fieldset><legend>Device password</legend>";
  appendPassword(html, "New device password", "devpass", true, 63);
  html += "<p class=\"hint\">Protects this setup network and firmware updates over Wi-Fi (OTA). 8-63 characters.</p></fieldset>";
  html += "<button type=\"submit\">Save and restart</button></form>";
  html += "<p class=\"hint\">Firmware " FIRMWARE_VERSION ", shelf ";
  html += static_cast<unsigned>(config::kShelfNumber);
  html += "</p>";
  html += FPSTR(kPageTail);
  server_.send(status, "text/html", html);
}
