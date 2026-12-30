# Invocato sullo stesso eseguibile ELF della conversione XEX.
if(NOT NM OR NOT EXISTS "${ELF}" OR NOT OUTPUT)
  message(FATAL_ERROR "Dump simboli nativi richiede NM, ELF, OUTPUT")
endif()
execute_process(COMMAND "${NM}" -n -C -S "${ELF}" OUTPUT_FILE "${OUTPUT}" COMMAND_ERROR_IS_FATAL ANY)
