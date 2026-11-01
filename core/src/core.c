#include "core.h"
#include "registros.h"
#include "decodificador.h"
#include "runner.h"

typedef enum
{
	EJECUCION_OK,
	EJECUCION_PAGE_FAULT,
	EJECUCION_ERROR
} t_resultado_ejecucion;

typedef struct
{
	t_rango_fisico *rangos;
	int cantidad;
} t_rango_logico;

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

static t_resultado_ejecucion traducir_rango(uint32_t jid, uint32_t direccion, uint32_t tamanio,
										   t_rango_logico *resultado, uint32_t *pagina_fault)
{
	resultado->rangos = NULL;
	resultado->cantidad = 0;
	if (tamanio == 0)
		return EJECUCION_OK;

	uint64_t fin = (uint64_t)direccion + tamanio;
	if (tam_pagina_core == 0 || fin > UINT32_MAX)
		return EJECUCION_ERROR;
	uint32_t primera = direccion / tam_pagina_core;
	uint32_t ultima = (uint32_t)(fin - 1) / tam_pagina_core;
	int cantidad = (int)(ultima - primera + 1);
	t_rango_fisico *rangos = calloc((size_t)cantidad, sizeof(t_rango_fisico));
	if (rangos == NULL)
		return EJECUCION_ERROR;

	uint32_t restante = tamanio;
	uint32_t actual = direccion;
	for (int i = 0; i < cantidad; i++)
	{
		uint32_t pagina = actual / tam_pagina_core;
		uint32_t desplazamiento = actual % tam_pagina_core;
		uint32_t marco;
		t_resultado_memoria estado;
		if (!placa_obtener_marco(socket_placa, jid, pagina, &marco, &estado) ||
			estado == RESULTADO_ERROR)
		{
			free(rangos);
			enviar_deslockeo_paginas(socket_placa, jid);
			return EJECUCION_ERROR;
		}
		if (estado == RESULTADO_PAGE_FAULT)
		{
			*pagina_fault = pagina;
			free(rangos);
			enviar_deslockeo_paginas(socket_placa, jid);
			return EJECUCION_PAGE_FAULT;
		}
		uint32_t tramo = tam_pagina_core - desplazamiento;
		if (tramo > restante)
			tramo = restante;
		rangos[i].direccion_fisica = marco * tam_pagina_core + desplazamiento;
		rangos[i].tamanio = tramo;
		actual += tramo;
		restante -= tramo;
	}
	resultado->rangos = rangos;
	resultado->cantidad = cantidad;
	return EJECUCION_OK;
}

static bool leer_rango(uint32_t jid, const t_rango_logico *rango, void *destino)
{
	uint32_t offset = 0;
	for (int i = 0; i < rango->cantidad; i++)
	{
		void *parcial = NULL;
		int tamanio = 0;
		if (!placa_leer_datos(socket_placa, jid, rango->rangos[i].direccion_fisica,
							  rango->rangos[i].tamanio, &parcial, &tamanio) ||
			tamanio != (int)rango->rangos[i].tamanio)
		{
			free(parcial);
			return false;
		}
		memcpy((uint8_t *)destino + offset, parcial, (size_t)tamanio);
		offset += (uint32_t)tamanio;
		free(parcial);
	}
	return true;
}

static bool escribir_rango(uint32_t jid, const t_rango_logico *rango, const void *origen)
{
	uint32_t offset = 0;
	for (int i = 0; i < rango->cantidad; i++)
	{
		if (!placa_escribir_datos(socket_placa, jid, rango->rangos[i].direccion_fisica,
								  rango->rangos[i].tamanio, (const uint8_t *)origen + offset))
			return false;
		offset += rango->rangos[i].tamanio;
	}
	return true;
}

static uint32_t valor_parametro(const t_parametro *parametro, t_registros *registros)
{
	if (parametro->tipo == PARAM_REG)
	{
		uint32_t valor = 0;
		obtener_valor_registro(registros, parametro->value.nombre_reg, &valor);
		return valor;
	}
	return parametro->value.numero;
}

static bool esperar_respuesta_syscall(uint32_t *valor)
{
	if (recibir_operacion(socket_planificador) != RESPUESTA_SYSCALL)
		return false;
	t_buffer *buffer = recibir_paquete(socket_planificador);
	int ok = recibir_int_de_buffer(buffer);
	*valor = recibir_uint32_de_buffer(buffer);
	limpiar_buffer(buffer);
	return ok != 0;
}

static t_resultado_ejecucion ejecutar_entrenamiento(uint32_t jid, const t_instruccion *inst,
													 t_registros *registros, uint32_t *pagina_fault)
{
	int cantidad_direcciones = 3;
	t_rango_logico rangos[4] = {0};
	for (int i = 0; i < cantidad_direcciones; i++)
	{
		uint32_t direccion = valor_parametro(&inst->parametros[i], registros);
		t_resultado_ejecucion estado = traducir_rango(jid, direccion, sizeof(uint32_t),
													  &rangos[i], pagina_fault);
		if (estado != EJECUCION_OK)
		{
			for (int j = 0; j < i; j++) free(rangos[j].rangos);
			return estado;
		}
	}

	uint32_t valores[4] = {0};
	int indices_lectura[3] = {0, 1, 2};
	int lecturas = inst->nombre == INST_UPDATE ? 3 : 2;
	for (int i = 0; i < lecturas; i++)
		if (!leer_rango(jid, &rangos[indices_lectura[i]], &valores[indices_lectura[i]]))
		{
			for (int j = 0; j < cantidad_direcciones; j++) free(rangos[j].rangos);
			return EJECUCION_ERROR;
		}

	uint32_t escrituras[2];
	int destinos[2];
	int cantidad_escrituras;
	nombre_registro registro_acumulador = REG_E1;
	uint32_t valor_acumulador = 0;
	if (inst->nombre == INST_UPDATE)
	{
		valores[1] = (valores[1] + valores[0]) / 2;
		valores[2] -= valores[1];
		escrituras[0] = valores[1];
		escrituras[1] = valores[2];
		destinos[0] = 1;
		destinos[1] = 2;
		cantidad_escrituras = 2;
	}
	else
	{
		registro_acumulador = inst->parametros[3].value.nombre_reg;
		valor_acumulador = valor_parametro(&inst->parametros[3], registros);
		valor_acumulador = inst->nombre == INST_FORWARD
							 ? valor_acumulador + valores[0] * valores[1]
							 : valor_acumulador - valores[0] * valores[1];
		valores[2] = valor_acumulador;
		escrituras[0] = valor_acumulador;
		destinos[0] = 2;
		cantidad_escrituras = 1;
	}

	bool ok = true;
	for (int i = 0; i < cantidad_escrituras; i++)
		if (!escribir_rango(jid, &rangos[destinos[i]], &escrituras[i]))
		{
			ok = false;
			break;
		}
	if (ok)
	{
		if (inst->nombre != INST_UPDATE)
			setear_valor_registro(registros, registro_acumulador, valor_acumulador);
		setear_valor_registro(registros, REG_E1, valores[0]);
		setear_valor_registro(registros, REG_E2, valores[1]);
		setear_valor_registro(registros, REG_E3, valores[2]);
		incrementar_pc(registros);
	}
	for (int i = 0; i < cantidad_direcciones; i++) free(rangos[i].rangos);
	return ok ? EJECUCION_OK : EJECUCION_ERROR;
}

static t_resultado_ejecucion ejecutar_syscall(uint32_t jid, const t_instruccion *inst,
											  t_registros *registros, bool *bloqueante,
											  bool *finalizado, uint32_t *pagina_fault,
											  t_motivo_devolucion *motivo)
{
	*bloqueante = false;
	*finalizado = false;
	if (inst->nombre == INST_EXIT)
	{
		incrementar_pc(registros);
		*motivo = MOTIVO_EXIT;
		*finalizado = true;
		return EJECUCION_OK;
	}

	t_tipo_syscall tipo;
	const char *nombre = "";
	uint32_t argumento = 0;
	t_rango_logico rango = {0};
	t_rango_fisico *rangos = NULL;
	int cantidad_rangos = 0;

	switch (inst->nombre)
	{
	case INST_INIT_JOB:
		tipo = SYSCALL_INIT_JOB;
		nombre = inst->parametros[0].value.str;
		break;
	case INST_ALLOC:
		tipo = SYSCALL_ALLOC;
		argumento = valor_parametro(&inst->parametros[1], registros);
		break;
	case INST_FREE:
		tipo = SYSCALL_FREE;
		argumento = valor_parametro(&inst->parametros[0], registros);
		break;
	case INST_LOAD_BATCH:
	case INST_LABEL:
	case INST_REPORT:
		tipo = inst->nombre == INST_LOAD_BATCH ? SYSCALL_LOAD_BATCH :
			   inst->nombre == INST_LABEL ? SYSCALL_LABEL : SYSCALL_REPORT;
		if (tipo == SYSCALL_LOAD_BATCH)
			nombre = inst->parametros[0].value.str;
		{
			uint32_t direccion = valor_parametro(&inst->parametros[tipo == SYSCALL_LOAD_BATCH ? 1 : 0], registros);
			uint32_t tamanio = valor_parametro(&inst->parametros[tipo == SYSCALL_LOAD_BATCH ? 2 : 1], registros);
			t_resultado_ejecucion estado = traducir_rango(jid, direccion, tamanio, &rango, pagina_fault);
			if (estado != EJECUCION_OK)
				return estado;
			rangos = rango.rangos;
			cantidad_rangos = rango.cantidad;
		}
		*bloqueante = true;
		break;
	default:
		return EJECUCION_ERROR;
	}

	incrementar_pc(registros);
	t_contexto_ejecucion contexto = contexto_desde_registros(registros);
	if (*bloqueante)
	{
		enviar_devolucion_contexto(socket_planificador, jid, &contexto, MOTIVO_SYSCALL_BLOQUEANTE);
		enviar_solicitud_syscall_ext(socket_planificador, jid, tipo, nombre, argumento, rangos, cantidad_rangos);
		free(rangos);
		return EJECUCION_OK;
	}

	enviar_solicitud_syscall_ext(socket_planificador, jid, tipo, nombre, argumento, NULL, 0);
	uint32_t respuesta = 0;
	bool ok = esperar_respuesta_syscall(&respuesta);
	if (ok && tipo == SYSCALL_ALLOC)
		setear_valor_registro(registros, inst->parametros[0].value.nombre_reg, respuesta);
	if (!ok)
	{
		log_error(logger_core, "## (%u) Falló la syscall %s", jid,
				  tipo == SYSCALL_INIT_JOB ? "INIT_JOB" : tipo == SYSCALL_ALLOC ? "ALLOC" : "FREE");
		*motivo = MOTIVO_EXIT;
		*finalizado = true;
	}
	return EJECUCION_OK;
}

static void ciclo_de_instruccion(t_registros *registros_core)
{
	while (1)
	{
		enviar_solicitud_job(socket_planificador);
		uint32_t jid;
		t_contexto_ejecucion contexto;
		char *path_ignorado;
		if (!recibir_job(socket_planificador, &jid, &contexto, &path_ignorado))
		{
			log_error(logger_core, "## Se perdió la conexión con el Planificador esperando un Job");
			return;
		}
		free(path_ignorado);
		actualizar_registros_desde_contexto(registros_core, &contexto);
		bool liberado = false;

		while (!liberado)
		{
			uint32_t pc;
			obtener_valor_registro(registros_core, REG_PC, &pc);
			log_info(logger_core, "## JID: %u - FETCH - Program Counter: %u", jid, pc);

			char *linea = NULL;
			if (!placa_obtener_instruccion(socket_placa, jid, pc, &linea))
			{
				t_contexto_ejecucion ctx = contexto_desde_registros(registros_core);
				enviar_devolucion_contexto(socket_planificador, jid, &ctx, MOTIVO_EXIT);
				free(linea);
				break;
			}
			t_instruccion instruccion = decodificar_instruccion(linea);
			log_info(logger_core, "## JID: %u - Ejecutando: %s", jid, linea);

			uint32_t pagina_fault = 0;
			t_motivo_devolucion motivo = MOTIVO_EXIT;
			bool bloqueante = false, finalizado = false;
			t_resultado_ejecucion estado = EJECUCION_OK;

			if (es_syscall(&instruccion))
				estado = ejecutar_syscall(jid, &instruccion, registros_core,
										  &bloqueante, &finalizado, &pagina_fault, &motivo);
			else if (instruccion.tipo == TYPE_TRAINING)
				estado = ejecutar_entrenamiento(jid, &instruccion, registros_core, &pagina_fault);
			else
				ejecutar_instruccion(&instruccion, registros_core);

			destruir_instruccion(&instruccion);
			free(linea);
			if (estado == EJECUCION_PAGE_FAULT)
			{
				log_info(logger_core, "## JID: %u - Page Fault - Página: %u", jid, pagina_fault);
				enviar_deslockeo_paginas(socket_placa, jid);
				t_contexto_ejecucion ctx = contexto_desde_registros(registros_core);
				enviar_devolucion_contexto_con_pagina(socket_planificador, jid, &ctx,
													  MOTIVO_PAGE_FAULT, pagina_fault);
				liberado = true;
				continue;
			}
			if (estado == EJECUCION_ERROR)
			{
				log_error(logger_core, "## (%u) Error al ejecutar la instrucción", jid);
				motivo = MOTIVO_EXIT;
				finalizado = true;
			}
			if (finalizado)
			{
				enviar_deslockeo_paginas(socket_placa, jid);
				t_contexto_ejecucion ctx = contexto_desde_registros(registros_core);
				enviar_devolucion_contexto(socket_planificador, jid, &ctx, motivo);
				liberado = true;
				continue;
			}
			if (bloqueante)
			{
				liberado = true;
				continue;
			}

			enviar_deslockeo_paginas(socket_placa, jid);
			if (hay_datos_pendientes(socket_planificador))
			{
				uint32_t jid_interrumpido;
				t_motivo_devolucion motivo_interrupcion;
				if (recibir_interrupcion(socket_planificador, &jid_interrumpido, &motivo_interrupcion) &&
					jid_interrumpido == jid)
				{
					log_info(logger_core, "## Interrupción recibida");
					t_contexto_ejecucion ctx = contexto_desde_registros(registros_core);
					enviar_devolucion_contexto_con_pagina(socket_planificador, jid, &ctx,
														  motivo_interrupcion, 0);
					liberado = true;
				}
			}
		}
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

	identificador_core = argv[2];
	config_core = iniciar_config(argv[1]);
	leer_config_core(config_core);

	char path_logger[128], nombre_logger[64];
	snprintf(path_logger, sizeof(path_logger), "core%s.log", identificador_core);
	snprintf(nombre_logger, sizeof(nombre_logger), "CORE_%s", identificador_core);
	logger_core = iniciar_logger(path_logger, nombre_logger, log_level);

	log_info(logger_core, "## Core <%s> iniciado", identificador_core);
	conectar_con_planificador();
	conectar_con_placa();
	log_info(logger_core, "## Core <%s> listo", identificador_core);

	t_registros *registros_core = crear_registros();
	ciclo_de_instruccion(registros_core);
	destruir_registros(registros_core);
	return EXIT_SUCCESS;
}
