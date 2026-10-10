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
	enviar_solicitud_job(socket_planificador, identificador_core);
	job = recibir_job(socket_planificador);

	jid = job->id;
	registros_core = job->registros;
	pc_core = job->program_counter;

	while (1)
	{
		bool hay_interrupcion = false;
		bool es_syscall_bloqueante = false;
		bool finalizo = false;

		// Podrian ser funciones de conexiones.h
		enviar_solicitud_instruccion(socket_placa, identificador_core, jid, pc_core);
		instruccion = recibir_instruccion(socket_placa);
		if (instruccion) 
		{
			// Decode -> Se puede usar enums e unions
			instruccion_decodificada = decodificar_instruccion(instruccion);

			es_syscall = es_syscall(instruccion_decodificada);
			if (!es_syscall) {
				// Execute -> cambian registros y program_counter. Puede usar dispatch table
				ejecutar(instruccion_decodificada, registros_core, pc_core); 
			}
		}

		if (es_syscall) {

			enviar_solicitud_syscall(socket_planificador, identificador_core, jid, instruccion_decodificada);
			respuesta_syscall = recibir_respuesta_syscall(socket_planificador);

			es_syscall_bloqueante = es_syscall_bloqueante(respuesta_syscall);
		}

		// Check Interrupt, se puede verificar buffer del socket. Operacion no bloqueante
		// Podria ser una funcion de conexiones.h, chequea si hay datos a recibir en el buffer del socket.
		hay_interrupcion = se_reciben_datos(socket_planificador);  
		
	
        if (hay_interrupcion || es_syscall_bloqueante)
        {
			//agregado fd
            t_motivo_devolucion motivo;
            if (es_syscall_bloqueante)
                motivo = MOTIVO_SYSCALL_BLOQUEANTE;
            else
                motivo = MOTIVO_QUANTUM;   // o MOTIVO_EXIT si la instrucción fue EXIT

            enviar_contexto(socket_planificador, identificador_core, jid,
                            registros_core, pc_core, motivo);

		// fin agregado fd

		// Solo por fin de quantum para esta entrega o Syscall EXIT.

	//		interrupcion = recibir_interrupcion(socket_planificador);  // Operacion bloqueante
	// se quito linea anterior ya que:
	// El problema es que recibir_interrupcion es bloqueante (lee del socket). Y este if se dispara por dos motivos distintos:
    // Fin de quantum → el Planificador sí te manda un paquete INTERRUPCION. 
	// Tenés que recibirlo.
    // Syscall bloqueante (ej: LOAD_BATCH) → el Planificador no te manda ninguna interrupción. 
	// Vos le avisaste que ibas a bloquear, él ya lo sabe, 
	// y está esperando el contexto. No hay nada que recibir.
	// Entonces, cuando el if se entra por syscall bloqueante, tu Core queda colgado en recibir_interrupcion esperando un paquete que nunca va a llegar. Deadlock.
			// Podrian ser funciones de conexiones.h
			// INTERRUPT podria ser un enum: t_interrupt_type { INTERRUPT, SYSCALL }
			enviar_contexto(socket_planificador, identificador_core, jid, registros_core, pc_core, INTERRUPT);
			enviar_solicitud_job(socket_planificador, identificador_core);
			job = recibir_job(socket_planificador);

			// Context Switch
			jid = job->id;
			registros_core = job->registros;
			pc_core = job->program_counter;

		}

		sleep(tiempo_ciclo_instruccion);
	}
	return EXIT_SUCCESS;
}
