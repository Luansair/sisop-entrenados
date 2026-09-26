#include "core.h"

int main(int argc, char *argv[])
{
	signal(SIGINT, liberar_recursos);

	if (argc < 3)
	{
		fprintf(stderr, "Uso: %s [Archivo Config] [Identificador]\n", argv[0]);
		exit(EXIT_FAILURE);
	}

	char *path_config = argv[1];
	identificador_core = argv[2];

	// INICIO CONFIG Y LOGGER (un archivo de log por instancia de Core)
	config_core = iniciar_config(path_config);
	leer_config_core(config_core);

	char path_logger[128];
	char nombre_logger[64];
	snprintf(path_logger, sizeof(path_logger), "core%s.log", identificador_core);
	snprintf(nombre_logger, sizeof(nombre_logger), "CORE_%s", identificador_core);

	logger_core = iniciar_logger(path_logger, nombre_logger, log_level);

	log_info(logger_core, "## Core <%s> iniciado", identificador_core);

	// el Core se conecta contra el Planificador y la Placa,
	// se identifica con HANDSHAKE en cada una y prueba la serialización con
	// un paquete de prueba.
	conectar_con_planificador();
	conectar_con_placa();

	log_info(logger_core, "## Core <%s> listo (Checkpoint 1 completo)", identificador_core);

	// TODO: ciclo de instrucción (Fetch/Decode/Execute/
	// Check Interrupt), MMU, syscalls, etc. Por ahora se mantiene el proceso
	// vivo para poder inspeccionar las conexiones ya establecidas.
	while (1)
	{
		bool hay_instruccion;
		bool hay_interrupcion;
		bool finalizo = false;

		// Podrian ser funciones de conexiones.h
		enviar_solicitud_instruccion(socket_placa, identificador_core, pc_core);
		instruccion = recibir_instruccion(socket_placa);
		if (instruccion) 
		{
			// Decode -> Se puede usar enums e unions
			instruccion_decodificada = decodificar_instruccion(instruccion);
			// Execute -> cambian registros y program_counter. Puede usar dispatch table
			finalizo = ejecutar(instruccion_decodificada);  
		}

		// Check Interrupt, se puede verificar buffer del socket. Operacion no bloqueante
		// Podria ser una funcion de conexiones.h, chequea si hay datos a recibir en el buffer del socket.
		hay_interrupcion = se_reciben_datos(socket_planificador);  
		
		if (hay_interrupcion)  // Solo por fin de quantum para esta entrega.
		{
			interrupcion = recibir_interrupcion(socket_planificador);  // Operacion bloqueante

			// Podrian ser funciones de conexiones.h
			enviar_contexto(socket_planificador, registros_core, pc_core);
			contexto_core = recibir_contexto(socket_planificador);

			// Context Switch
			registros_core = contexto_core->registros;
			pc_core = contexto_core->program_counter;

		}
		if (finalizo)
		{
			enviar_finalizacion(socket_planificador, registros_core, pc_core);
		}

		sleep(tiempo_ciclo_instruccion);
	}
	return EXIT_SUCCESS;
}
