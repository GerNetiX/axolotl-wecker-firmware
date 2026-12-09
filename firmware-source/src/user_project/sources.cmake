set(GERNETIX_PROJECT_SOURCES
  "${CMAKE_CURRENT_LIST_DIR}/src/user_main.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/game_application.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/nibbles.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/frogger.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/arkanoid.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/cat_jump.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/space_invaders.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/pac_maze.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/pipe_puzzle.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/aquarium_games.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/settings_application.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/wifi_setup_application.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/esp_wifi_platform.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/clock_model.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/project_clock.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/berlin_time.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/screen_view.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/board_adapter.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/board_i2c.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/sound_driver.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/src/alarm_tones.cpp"
)
set(GERNETIX_PROJECT_INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}/include")
set(GERNETIX_PROJECT_REQUIRES
  esp_lcd esp_driver_gpio esp_driver_i2c esp_driver_spi esp_driver_ledc
  esp_driver_uart esp_timer esp_driver_i2s esp_adc esp_netif esp_wifi nvs_flash json
)
