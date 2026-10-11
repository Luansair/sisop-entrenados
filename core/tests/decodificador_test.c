#include <cspecs/cspec.h>
#include <decodificador.h>

context(decodificador) {
    describe("decodificar_instruccion") {
        it("Decodifica una instrucción NOOP que no tiene parámetros") {
            char *linea = "NOOP";
            t_instruccion *inst = decodificar_instruccion(linea);

            should_ptr(inst) not be null;
            if (!inst) return;

            nombre_inst nombre;
            uint8_t cant_parametros;
            obt_nombre_inst(inst, &nombre);
            obt_cant_param_inst(inst, &cant_parametros);

            should_int(nombre) be equal to(INST_NOOP);
            should_int(cant_parametros) be equal to(0);

            destruir_instruccion(inst);
        } end

        it("Decodifica una instrucción SET cuyo segundo parámetro es un número") {
            char *linea = "SET P0 42";
            t_instruccion *inst = decodificar_instruccion(linea);

            should_ptr(inst) not be null;
            if (!inst) return;

            nombre_inst nombre;
            uint8_t cantidad;
            nombre_registro reg;
            uint32_t numero;

            obt_nombre_inst(inst, &nombre);
            obt_cant_param_inst(inst, &cantidad);
            obt_reg_param_inst(inst, PARAM_1, &reg);
            obt_num_param_inst(inst, PARAM_2, &numero);

            should_int(nombre) be equal to(INST_SET);
            should_int(cantidad) be equal to(2);
            should_int(reg) be equal to(REG_P0);
            should_int(numero) be equal to(42);

            destruir_instruccion(inst);
        } end

        it("Decodifica una Syscall INIT_JOB cuyo parámetro es un string") {
            char linea[] = "INIT_JOB pruebas";
            t_instruccion *inst = decodificar_instruccion(linea);

            should_ptr(inst) not be null;
            if (!inst) return;

            nombre_inst nombre;
            uint8_t cantidad;
            char *str = NULL;

            obt_nombre_inst(inst, &nombre);
            obt_cant_param_inst(inst, &cantidad);
            obt_str_param_inst(inst, PARAM_1, &str);

            should_int(nombre) be equal to(INST_INIT_JOB);
            should_int(cantidad) be equal to(1);
            should_ptr(str) not be null;
            if (!str) {
                destruir_instruccion(inst);
                return;
            }
            should_string(str) be equal to("pruebas");

            destruir_instruccion(inst);
        } end
    } end
}
