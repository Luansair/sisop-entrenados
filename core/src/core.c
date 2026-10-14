#include "core.h"
#include "registros.h"
#include "decodificador.h"
#include "runner.h"
#include "pseudocodigo.h"

void context_switch(t_registros *registros, uint32_t *jid) {
	return;
}

static t_contexto_ejecucion contexto_desde_registros(t_registros *registros)
{
	t_valores_reg valores;
	obtener_valores_registros(registros, &valores);

	t_contexto_ejecucion contexto;
	memcpy(contexto.registros, valores.v, sizeof(contexto.registros));
	return contexto;
}

static void actualizar_registros_desde_contexto(t_registros *registros, const t_contexto_ejecucion *contexto)
{
	t_valores_reg valores;
	memcpy(valores.v, contexto->registros, sizeof(valores.v));
	actualizar_registros(registros, &valores);
}

/**
 * Ciclo de instrucción simplificado para el Checkpoint 2 (Planificación y
 * Ejecución Básica): todavía no hay Placa/MMU, así que este Core de prueba
 * no pide instrucciones por PC a la Placa como en el diseño final. En su
 * lugar, el Planificador le manda el path de un archivo de pseudocódigo
 * junto con el Job (ver enviar_job() en utils/conexiones.c) y el Core lo
 * carga entero una sola vez. Cuando se integre memoria/paginación, este
 * ciclo pasa a pedirle cada instrucción a la Placa.
 */
static void ciclo_de_instruccion(t_registros *registros_core)
{
	while (1)
	{
		enviar_solicitud_job(socket_planificador);

		uint32_t jid;
		t_contexto_ejecucion contexto;
		char *path_pseudocodigo;

		if (!recibir_job(socket_planificador, &jid, &contexto, &path_pseudocodigo))
		{
			log_error(logger_core, "## Se perdió la conexión con el Planificador esperando un Job");
			return;
		}

		actualizar_registros_desde_contexto(registros_core, &contexto);

		t_list *instrucciones = cargar_pseudocodigo(path_pseudocodigo);
		if (instrucciones == NULL)
		{
			log_error(logger_core, "## (%u) No se pudo abrir el pseudocódigo <%s>", jid, path_pseudocodigo);
			free(path_pseudocodigo);
			continue;
		}
		free(path_pseudocodigo);

		bool liberado = false;

		while (!liberado)
		{
			uint32_t pc;
			obtener_valor_registro(registros_core, REG_PC, &pc);

			if (pc >= list_size(instrucciones))
			{
				log_warning(logger_core, "## (%u) PC <%u> fuera de rango, se corta la ejecución", jid, pc);
				t_contexto_ejecucion ctx = contexto_desde_registros(registros_core);
				enviar_devolucion_contexto(socket_planificador, jid, &ctx, MOTIVO_EXIT);
				liberado = true;
				break;
			}

			char *linea = list_get(instrucciones, pc);
			t_instruccion instruccion = decodificar_instruccion(linea);

			ejecutar_instruccion(&instruccion, registros_core);

			if (instruccion.nombre == INST_EXIT)
			{
				t_contexto_ejecucion ctx = contexto_desde_registros(registros_core);
				enviar_devolucion_contexto(socket_planificador, jid, &ctx, MOTIVO_EXIT);
				liberado = true;
				continue;
			}

			// Check Interrupt no bloqueante: sólo nos puede llegar una
			// INTERRUPCION por fin de Quantum en este checkpoint.
			if (hay_datos_pendientes(socket_planificador))
			{
				uint32_t jid_interrumpido;
				t_motivo_devolucion motivo;

				if (recibir_interrupcion(socket_planificador, &jid_interrumpido, &motivo))
				{
					t_contexto_ejecucion ctx = contexto_desde_registros(registros_core);
					enviar_devolucion_contexto(socket_planificador, jid, &ctx, motivo);
					liberado = true;
				}
			}
		}

		list_destroy_and_destroy_elements(instrucciones, free);
	}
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

	log_info(logger_core, "## Core <%s> listo - Checkpoint 2 (sin Placa/MMU todavía)", identificador_core);

	t_registros *registros_core = crear_registros();
	ciclo_de_instruccion(registros_core);
	destruir_registros(registros_core);

	return EXIT_SUCCESS;
}
