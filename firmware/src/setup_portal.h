/**
 * @file setup_portal.h
 * @brief Setup portal: the shelf opens its own Wi-Fi network with a settings page for a phone.
 */
#pragma once

#include <DNSServer.h>
#include <WebServer.h>

#include "network_settings.h"

/**
 * @brief Access point `SmartShelf-<n>`, captive DNS and a web form at http://192.168.4.1.
 *
 * The phone joins the network (WPA2, device password) and usually opens the
 * page by itself. After a successful save the settings go to the flash and
 * the ESP32 restarts with them.
 */
class SetupPortal {
 public:
  /**
   * @brief Opens the access point and starts the web server.
   * @param current Settings shown in the form (passwords are never sent back).
   * @param closeWhenIdle Restart after @ref config::kSetupIdleTimeoutMs without requests; off while nothing is configured.
   */
  void begin(const shelf::NetworkSettings& current, bool closeWhenIdle);

  /**
   * @brief Serves requests, handles the delayed restart and the idle timeout; call from `loop()`.
   * @param nowMs Current `millis()`.
   */
  void tick(uint32_t nowMs);

  /** @brief Whether the portal is open. */
  bool active() const { return active_; }

  /** @brief Name of the access point. */
  const char* apName() const { return apName_; }

 private:
  /** @brief GET /: the settings form. */
  void handleForm();
  /** @brief POST /save: validates, saves and schedules the restart. */
  void handleSave();
  /** @brief Any other URL: redirect to the form (captive portal detection on phones). */
  void handleRedirect();
  /**
   * @brief Sends the form page.
   * @param form Values to show.
   * @param error Message above the form, or `nullptr`.
   * @param status HTTP status code.
   */
  void sendForm(const shelf::NetworkSettings& form, const char* error, int status);

  WebServer server_{80};
  DNSServer dns_;
  shelf::NetworkSettings settings_;
  bool active_ = false;
  bool closeWhenIdle_ = true;
  uint32_t lastRequestMs_ = 0;
  uint32_t restartAtMs_ = 0;
  bool restartPending_ = false;
  char apName_[24] = {0};
};
