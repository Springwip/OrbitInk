cmake_minimum_required(VERSION 3.16)
project(crosspoint_reader_tests C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)

FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.17.0
)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

add_library(crosspoint_test_common INTERFACE)
target_include_directories(crosspoint_test_common INTERFACE
  ${REPO_ROOT}
  ${REPO_ROOT}/lib
  ${REPO_ROOT}/lib/MemoryBudget
)
target_compile_options(crosspoint_test_common INTERFACE
  -Wall
  -Wextra
  -pedantic
)

enable_testing()
include(GoogleTest)

# SDK libraries the firmware builds with patches/freeink-sdk applied (scripts/apply_sdk_patches.py):
# native tests compile a patched copy in the build folder, never the submodule as checked out.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(ORBITINK_PATCHED_SDK "${CMAKE_BINARY_DIR}/patched-sdk")
set(ORBITINK_PATCHED_SDK_LIBS libs/assets/ProgressiveJpeg libs/assets/ImageToneMapper)
set(ORBITINK_PATCHED_SDK_PATCHES 0008-progressive-jpeg-reduced-scale.patch 0009-tone-mapper-panel-levels.patch)
execute_process(
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/sdk_patched_copy.py ${ORBITINK_PATCHED_SDK}
          --libs ${ORBITINK_PATCHED_SDK_LIBS} --patches ${ORBITINK_PATCHED_SDK_PATCHES}
  RESULT_VARIABLE patched_sdk_result)
if(NOT patched_sdk_result EQUAL 0)
  message(FATAL_ERROR "Could not prepare the patched SDK copy for native tests")
endif()
foreach(patch ${ORBITINK_PATCHED_SDK_PATCHES})
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${REPO_ROOT}/patches/freeink-sdk/${patch})
endforeach()
set(SDK_PROGRESSIVE_JPEG_DIR ${ORBITINK_PATCHED_SDK}/libs/assets/ProgressiveJpeg)
set(SDK_IMAGE_TONE_MAPPER_DIR ${ORBITINK_PATCHED_SDK}/libs/assets/ImageToneMapper)

# lib/StoragePaths names the SD folders for firmware code compiled by every test.
include_directories(${REPO_ROOT}/lib/StoragePaths)

add_subdirectory(streaming_json_parser)
add_subdirectory(release_json_parser)
add_subdirectory(differential_rounding)
add_subdirectory(hyphenation_eval)
add_subdirectory(utf8_compose)
add_subdirectory(unique_codepoint_set)
add_subdirectory(minibidi_arabic)
add_subdirectory(combining_marks)
add_subdirectory(preview_block_locator)
add_subdirectory(text_pool)
add_subdirectory(clip_word_store)
add_subdirectory(clipping_page_locator)
add_subdirectory(silent_restart_token)
add_subdirectory(boot_rescue)
add_subdirectory(clipping_preview)
add_subdirectory(clipping_store)
add_subdirectory(hal_file_write_anchor)
add_subdirectory(dict_layout)
add_subdirectory(reader_progress_save_debouncer)
add_subdirectory(reader_progress_keeper)
add_subdirectory(calibre_progress)
add_subdirectory(reader_tilt_page_turn)
add_subdirectory(epub_link_return_state)
add_subdirectory(manual_page_turn_queue)
add_subdirectory(page_count_estimator)
add_subdirectory(book_page_estimate)
add_subdirectory(section_page_index)
add_subdirectory(section_persistence)
add_subdirectory(compact_table_layout)
add_subdirectory(quick_lock)
add_subdirectory(frontlight_schedule)
add_subdirectory(stats_period)
add_subdirectory(pinch_font_resize)
add_subdirectory(font_catalog_index)
add_subdirectory(ui_font_errors)
add_subdirectory(sd_card_font_intervals)
add_subdirectory(reader_font_sizes)
add_subdirectory(reader_status_bar_tap_target)
add_subdirectory(reader_status_bar_config)
add_subdirectory(date_formatting)
add_subdirectory(two_finger_swipe)
add_subdirectory(edge_slide)
add_subdirectory(option_popup)
add_subdirectory(trace_timing)
add_subdirectory(clock_zone)
add_subdirectory(hal_civil_time)
add_subdirectory(hal_vcom_nvs)
add_subdirectory(battery_level)
add_subdirectory(progress_frame_pacer)
add_subdirectory(wall_clock_ntp)
add_subdirectory(storage_migration)
add_subdirectory(sleep_wake_policy)
add_subdirectory(sleep_image_deck)
add_subdirectory(firmware_board_tag)
add_subdirectory(ota_staging_guard)
add_subdirectory(boot_image_switch)
add_subdirectory(firmware_image_check)
add_subdirectory(session_scope)
add_subdirectory(shown_percent)
add_subdirectory(reading_reset)
add_subdirectory(reading_status)
add_subdirectory(firmware_version)
add_subdirectory(version_tag)
add_subdirectory(font_cache_manager)
add_subdirectory(reader_drawer_model)
add_subdirectory(stable_page_navigation)
add_subdirectory(touch_reader_preview)
add_subdirectory(dictionary_word_parts)
add_subdirectory(dictionary_lookup)
add_subdirectory(inflection_rules)
add_subdirectory(chapter_marks)
add_subdirectory(chapter_group_estimate)
add_subdirectory(bookorbit_position_minter)
add_subdirectory(recent_pages)
add_subdirectory(tap_zones)
add_subdirectory(lookup_history)
add_subdirectory(ligature_guard)
add_subdirectory(chapter_html_slim_parser)
add_subdirectory(txt_reader)
add_subdirectory(korean_line_breaking)
add_subdirectory(input_release_guard)
add_subdirectory(release_suppression)
add_subdirectory(bitmap_resample)
add_subdirectory(png_tone_mapper)
add_subdirectory(png_to_bmp)
add_subdirectory(bmp_to_bmp)
add_subdirectory(mono_dither)
add_subdirectory(bookorbit_device_path)
add_subdirectory(bookorbit_smart_sync)
add_subdirectory(bookorbit_library_sync)
add_subdirectory(bookorbit_book_states)
add_subdirectory(bookorbit_sync_persistence)
add_subdirectory(ota_release_choice)
add_subdirectory(metalio_hl_init)
add_subdirectory(bookorbit_sidecar_state)
add_subdirectory(jpeg_decoder)
add_subdirectory(progressive_jpeg)
add_subdirectory(jpeg_mapped_decode)
add_subdirectory(pxc_v2)
add_subdirectory(memory_policy)
add_subdirectory(epub_grayscale)
add_subdirectory(ui_symbol_fallback)
add_subdirectory(display_fonts)
add_subdirectory(session_summary)
add_subdirectory(orbitink_format)
add_subdirectory(absolute_grayscale)
add_subdirectory(buffered_file)
add_subdirectory(ota_boot_switch)
add_subdirectory(http_redirect_policy)
add_subdirectory(http_downloader)
add_subdirectory(hal_file_stream)
add_subdirectory(koreader_xpath_resolver)
add_subdirectory(fs_helpers)
add_subdirectory(persistable_store_atomic)
add_subdirectory(book_reading_stats_atomic)
add_subdirectory(reading_daily_minutes)
add_subdirectory(bookorbit_home_reading_data)
add_subdirectory(opds_parser)
add_subdirectory(library_text)
add_subdirectory(library_format)
add_subdirectory(library_index_file)
add_subdirectory(content_opf_parser)
add_subdirectory(toc_spine_memo)
add_subdirectory(adobe_font_obfuscation)
add_subdirectory(library_builder)
add_subdirectory(file_batch_ops)
add_subdirectory(library_input_buffer)
add_subdirectory(redraw_touch_queue)
add_subdirectory(touch_contact_probe)
add_subdirectory(library_recent_order)
add_subdirectory(library_groups)
add_subdirectory(tone_layer)
add_subdirectory(scalable_fonts)
add_subdirectory(glyph_bitmap)
add_subdirectory(daily_reading_stats)
add_subdirectory(stats_storage)
add_subdirectory(sync_files)
add_subdirectory(sync_pending)
add_subdirectory(sync_ids)
add_subdirectory(sync_parked)
add_subdirectory(opds_server_store)
add_subdirectory(support_info)
add_subdirectory(log_retention)
add_subdirectory(diagnostics)
add_subdirectory(diagnostics_metrics)
add_subdirectory(bookorbit_device_scan)
add_subdirectory(settings_persistence)
add_subdirectory(legacy_store_migration)
add_subdirectory(progress_faults)
add_subdirectory(bookmark_faults)
add_subdirectory(bookorbit_sync_stores_faults)
add_subdirectory(download_index_faults)
add_subdirectory(screen_calibration)
add_subdirectory(keyboard_tips)
add_subdirectory(interval_selection_layout)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME CrashTaskContextRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_crash_task_context.py)
add_test(NAME NoInsecureTlsRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_no_insecure_tls.py)
add_test(NAME CatalogChildConnectionRelease
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_catalog_child_release.py)
add_test(NAME RedrawTouchQueueWiring
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_redraw_touch_queue_wiring.py)
add_test(NAME EpubBookMetadataBounds
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_epub_book_metadata_bounds.py)
add_test(NAME EpubMetadataBuildIo
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_epub_metadata_build_io.py)
add_subdirectory(frontlight_settings_boot)
add_subdirectory(settings_theme_migration)
add_subdirectory(eego_frontlight)
add_subdirectory(eego_uid)
add_test(NAME TransferReliabilityRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_transfer_reliability.py)
add_test(NAME UsbDriveStorageRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/test_usb_drive_storage.py)
add_test(NAME ReaderCopyRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_reader_copy_regressions.py)
add_test(NAME WebDavGetRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/test_webdav_get.py)
add_test(NAME ImageProbeFramebufferRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/test_image_probe_framebuffer.py)
add_subdirectory(asset_cache_storage)
add_subdirectory(language_cache)
add_subdirectory(hyphenation_pack)
add_test(NAME UploadFailureRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_upload_cancellation.py)
add_test(NAME StorageAndBrowsingRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_storage_and_browsing_ports.py)
add_test(NAME RecentTxtProgressRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_recent_txt_progress.py)
add_test(NAME DecodedImageRevisionRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_decoded_image_revision.py)
add_test(NAME OptimizerCacheSeedRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_optimizer_cache_seed.py)
add_test(NAME WifiAutoConnectRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_wifi_auto_connect.py)
add_test(NAME WifiScanRetryRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_wifi_scan_retry.py)
add_test(NAME ReaderSectionAccessRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_reader_section_access.py)
add_subdirectory(book_loading_feedback)
add_subdirectory(otf_fonts)
add_subdirectory(asset_catalog)
add_subdirectory(asset_download)
add_subdirectory(asset_companion_index)
add_subdirectory(asset_companion_store)
add_subdirectory(asset_catalog_signature)
add_subdirectory(tls_trust)
add_subdirectory(http_header)
add_subdirectory(swipe_delete)
add_subdirectory(touch_action_buttons)
add_test(NAME HyphenationAssetPublicationRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_hyphenation_asset_publication.py)
add_test(NAME DisplaySdkCompatibilityRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_display_sdk_compatibility.py)

add_subdirectory(reading_session_journal)
add_subdirectory(reading_session_checkpoint)
add_subdirectory(protected_paths)
add_subdirectory(plugin_manifest_classification)
add_subdirectory(plugin_catalog_paging)
add_subdirectory(plugin_http_policy)
add_subdirectory(plugin_bundle)
add_test(NAME PluginDownloadLifecycleRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_plugin_download_lifecycle.py)
add_subdirectory(plugin_picker_layout)
add_subdirectory(plugin_details)
add_subdirectory(reader_session)
add_subdirectory(reader_plugin_events)
add_subdirectory(plugin_event_outbox)
add_subdirectory(plugin_event_budget)
add_subdirectory(ipc_task_stack)
add_subdirectory(hal_power_manager)
add_subdirectory(hal_frontlight)
add_subdirectory(input_wake)
add_subdirectory(button_navigation)
add_subdirectory(button_capture)
add_test(NAME ReaderRestartStatsRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/test_reader_restart_stats.py)
add_test(NAME ReaderStatsLatencyRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/test_reader_stats_latency.py)
add_test(NAME BookmarkListMemoryRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_bookmark_list_memory.py)
add_subdirectory(bookmark_store)
add_test(NAME UpstreamPortRegressions
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_upstream_ports.py)
add_test(NAME SharedBuiltinFontTables
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_shared_builtin_font_tables.py)
add_subdirectory(gif_support)
add_subdirectory(clipping_sync)
add_subdirectory(progress_slots)
add_test(NAME PluginNetworkBootRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_plugin_network_boot.py)
FetchContent_GetProperties(arduinojson)
add_test(NAME PluginJobHeapRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_plugin_job_heap.py
    --json-include ${arduinojson_SOURCE_DIR}/src)
find_program(NODE_EXECUTABLE node)
if(NODE_EXECUTABLE)
  add_test(NAME TransferWebSocketRegression
    COMMAND ${NODE_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_transfer_websocket.cjs)
endif()
add_subdirectory(progress_sync)
add_subdirectory(sync_server_url)
add_test(NAME WebDavCredentialsRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_webdav_credentials.py)
add_test(NAME TlsFragmentConfigRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/test_tls_fragment_config.py)
# Skipped, not failed, on a machine without the PlatformIO CLI (CI requires it).
set_tests_properties(TlsFragmentConfigRegression PROPERTIES SKIP_RETURN_CODE 77)
add_subdirectory(bookorbit_download_index)
add_subdirectory(synopsis_cache)
add_subdirectory(bookorbit_home_pages)
add_subdirectory(bookorbit_plugin_version)
add_test(NAME BmpRowWindowTest
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_bmp_row_window.py)
add_test(NAME IdleTtfLookaheadGuardsTest
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_idle_ttf_lookahead.py)

add_test(NAME EegoPanelIdleRegression
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_eego_panel_idle.py)

add_test(NAME ReaderMetricsTest
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_reader_metrics.py)
