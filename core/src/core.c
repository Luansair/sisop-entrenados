#include "core.h"
#include "registros.h"
#include "decodificador.h"
#include "runner.h"

void context_switch(t_registros *registros, uint32_t *jid) {
	return;
}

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
	/*
	enviar_solicitud_job(socket_planificador, identificador_core);
	t_job_ctx job = recibir_job(socket_planificador);

	uint32_t jid = job->id;
	t_registros registros_core = crear_registros(job->registros);
	uint32_t pc_core = obtener_valor_registro(registros_core, REG_PC);

	while (1)
	{
		bool hay_interrupcion = false;
		bool es_syscall = false;
		bool es_syscall_bloqueante = false;
		bool finalizo = false;

		// Podrian ser funciones de conexiones.h
		enviar_solicitud_instruccion(socket_placa, identificador_core, jid, pc_core);
		char *instruccion = recibir_instruccion(socket_placa);
		if (instruccion) 
		{
			// Decode -> Se puede usar enums e unions
			t_instruccion instruccion_decodificada = decodificar_instruccion(instruccion);

			es_syscall = es_syscall(&instruccion_decodificada);
			ejecutar_instruccion(&instruccion_decodificada, &registros_core); 

		}

		if (es_syscall) {

			enviar_solicitud_syscall(socket_planificador, identificador_core, jid, "Una syscall");
			es_syscall_bloqueante = recibir_respuesta_syscall(socket_planificador);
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
			enviar_contexto(socket_planificador, identificador_core, jid, registros_core, MOTIVO_INTERRUPCION);
			recibir_confirmacion_contexto(socket_planificador);  // Se puede asumir que siempre funciona o logear error

			enviar_solicitud_job(socket_planificador, identificador_core);
			t_job_ctx job = recibir_job(socket_planificador);

			// Context Switch
			jid = job->id;
			actualizar_registros(&registros_core, job->registros);
			pc_core = obtener_valor_registro(registros_core, REG_PC);
		}
	}
	*/
	return EXIT_SUCCESS;
}
