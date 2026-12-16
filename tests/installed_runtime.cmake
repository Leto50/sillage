set(stage "${build_dir}/test-install")
set(prefix "/Sillage test prefix")
file(REMOVE_RECURSE "${stage}")
execute_process(
  COMMAND "${CMAKE_COMMAND}" -E env "DESTDIR=${stage}"
    "${CMAKE_COMMAND}" --install "${build_dir}" --prefix "${prefix}" --config "${config}"
  COMMAND_ERROR_IS_FATAL ANY)

foreach(dir IN ITEMS bindir libexecdir datadir)
  if(NOT IS_ABSOLUTE "${${dir}}")
    set(${dir} "${prefix}/${${dir}}")
  endif()
endforeach()
execute_process(
  COMMAND "${stage}${libexecdir}/sillage/sendspin-cli" --version
  OUTPUT_VARIABLE version COMMAND_ERROR_IS_FATAL ANY)
if(NOT version MATCHES "^sendspin-cli 1[.]0[.]1[\r\n]+.*v0[.]10[.]0")
  message(FATAL_ERROR "Unexpected installed runtime: ${version}")
endif()
file(STRINGS "${stage}${datadir}/applications/sillage.desktop" launcher REGEX "^Exec=")
if(NOT launcher STREQUAL "Exec=\"${bindir}/sillage\"")
  message(FATAL_ERROR "Unexpected installed launcher: ${launcher}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -E env
  "QT_FORCE_STDERR_LOGGING=1" "QT_QPA_PLATFORM=offscreen" "QT_QUICK_BACKEND=software"
  "XDG_CONFIG_HOME=${stage}/config" "PATH=/usr/bin:/bin"
  "${stage}${bindir}/sillage" --smoke COMMAND_ERROR_IS_FATAL ANY)
