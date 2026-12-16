set(sendspin_version 1.0.1)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64)$")
  set(sendspin_arch x86_64)
  set(sendspin_sha256 b4b8b06789979295fbc24e858f5c546959e24bb619dab167db372138d0d1e8bd)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
  set(sendspin_arch arm64)
  set(sendspin_sha256 5d3c84394dd2af0b40bfdcf6473b08209747485cec602d34eedd46421da4a4f6)
else()
  message(FATAL_ERROR "No bundled Sendspin runtime for ${CMAKE_SYSTEM_PROCESSOR}")
endif()

set(sendspin_release "sendspin-cli-${sendspin_version}-linux-${sendspin_arch}")
set(sendspin_dir "${CMAKE_CURRENT_BINARY_DIR}/_deps")
set(SILLAGE_SENDSPIN_ARCHIVE "" CACHE FILEPATH "Local copy of the pinned Sendspin release archive")
if(SILLAGE_SENDSPIN_ARCHIVE)
  set(sendspin_archive "${SILLAGE_SENDSPIN_ARCHIVE}")
else()
  set(sendspin_archive "${sendspin_dir}/${sendspin_release}.tar.gz")
  set(sendspin_url "https://github.com/Sendspin/sendspin-cpp-cli/releases/download/v${sendspin_version}")
  file(DOWNLOAD "${sendspin_url}/${sendspin_release}.tar.gz" "${sendspin_archive}"
    EXPECTED_HASH "SHA256=${sendspin_sha256}" TLS_VERIFY ON TIMEOUT 120)
endif()
file(SHA256 "${sendspin_archive}" actual_sendspin_sha256)
if(NOT actual_sendspin_sha256 STREQUAL sendspin_sha256)
  message(FATAL_ERROR "Unexpected SHA-256 for ${sendspin_archive}")
endif()
file(ARCHIVE_EXTRACT INPUT "${sendspin_archive}" DESTINATION "${sendspin_dir}")
set(sendspin_root "${sendspin_dir}/${sendspin_release}/usr/local")
set(sendspin_program "${sendspin_root}/bin/sendspin-cli")

# Keep the development override confined to the build tree. Installs use the pinned release.
set(SILLAGE_SENDSPIN_CLI "" CACHE FILEPATH "Optional CLI override for development runs")
set(sendspin_build_program "${sendspin_program}")
if(SILLAGE_SENDSPIN_CLI)
  set(sendspin_build_program "${SILLAGE_SENDSPIN_CLI}")
endif()
add_custom_target(sillage_audio
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:sillage>"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${sendspin_build_program}" "$<TARGET_FILE_DIR:sillage>/sendspin-cli"
  VERBATIM)
add_dependencies(sillage sillage_audio)

file(RELATIVE_PATH sendspin_runtime "${CMAKE_INSTALL_FULL_BINDIR}"
  "${CMAKE_INSTALL_FULL_LIBEXECDIR}/sillage/sendspin-cli")
target_compile_definitions(musicassistant PRIVATE SILLAGE_SENDSPIN_RUNTIME="${sendspin_runtime}")
install(PROGRAMS "${sendspin_program}" DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}/sillage")
install(FILES "${sendspin_root}/share/doc/sendspin-cli/LICENSE"
  DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/sillage/sendspin" RENAME sendspin-cli)
install(DIRECTORY assets/licenses/sendspin/
  DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/sillage/sendspin")
