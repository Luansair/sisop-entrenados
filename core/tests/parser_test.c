#include <cspecs/cspec.h>
#include "../src/instruction/parser.h"

context(parser) {
    describe("parse_instruction") {
        it("Parse a NOOP instruction with no parameters") {
            char *linea = "NOOP";
            t_instruccion *inst = parse_instruction(linea);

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

        it("Parse a SET instruction whose second parameter is a number") {
            char *linea = "SET P0 42";
            t_instruccion *inst = parse_instruction(linea);

            should_ptr(inst) not be null;
            if (!inst) return;

            nombre_inst nombre;
            uint8_t cantidad;
            reg_name reg;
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

        it("Parse an INIT_JOB instruction with a string parameter") {
            char linea[] = "INIT_JOB pruebas";
            t_instruccion *inst = parse_instruction(linea);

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
