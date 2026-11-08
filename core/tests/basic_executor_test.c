#include <cspecs/cspec.h>
#include <execution/basic_executor.h>

context(basic_executor) {
    describe("ejecutar_instruccion") {
        it("Ejecuta una instrucción NOOP que solo actualiza el PC") {
            t_instruccion *inst = crear_instruccion(INST_NOOP, TYPE_BASIC);

            should_ptr(inst) not be null;
            if (!inst) return;

            t_registros *registros = crear_registros();

            should_ptr(registros) not be null;
            if (!registros) {
                destruir_instruccion(inst);
                return;
            }

            int res = execute_basic_inst(inst, registros);
            should_int(res) be equal to(0);

            uint32_t pc_value;
            res = obtener_valor_registro(registros, REG_PC, &pc_value);

            should_int(res) be equal to(0);
            should_int(pc_value) be equal to(1);

            destruir_registros(registros);
            destruir_instruccion(inst);
        } end

        it("Ejecuta una instrucción SET con un valor inmediato y se chequea el registro modificado") {
            // ARRANGE
            t_instruccion *inst = crear_instruccion(INST_SET, TYPE_BASIC);
            should_ptr(inst) not be null;
            if (!inst) return;
            
            agr_reg_param_inst(inst, REG_P0);
            agr_num_param_inst(inst, 42);

            t_registros *registros = crear_registros();

            should_ptr(registros) not be null;
            if (!registros) return;
            
            // ACT
            int res = execute_basic_inst(inst, registros);
            should_int(res) be equal to(0);

            // ASSERT
            uint32_t reg_value;
            res = obtener_valor_registro(registros, REG_P0, &reg_value);

            should_int(res) be equal to(0);
            should_int(reg_value) be equal to(42);

            destruir_registros(registros);
            destruir_instruccion(inst);
        } end

        it("Ejecuta una instrucción SUM con un valor inmediato") {
            t_instruccion *inst = crear_instruccion(INST_SUM, TYPE_BASIC);
            should_ptr(inst) not be null;
            if (!inst) return;

            agr_reg_param_inst(inst, REG_P0);
            agr_num_param_inst(inst, 5);

            t_registros *registros = crear_registros();
            should_ptr(registros) not be null;
            if (!registros) {
                destruir_instruccion(inst);
                return;
            }

            setear_valor_registro(registros, REG_P0, 10);

            int res = execute_basic_inst(inst, registros);
            should_int(res) be equal to(0);

            uint32_t valor;
            obtener_valor_registro(registros, REG_P0, &valor);

            should_int(valor) be equal to(15);

            destruir_registros(registros);
            destruir_instruccion(inst);
        } end

        it("Ejecuta una instrucción SUB con un valor inmediato") {
            t_instruccion *inst = crear_instruccion(INST_SUB, TYPE_BASIC);
            should_ptr(inst) not be null;
            if (!inst) return;

            agr_reg_param_inst(inst, REG_P0);
            agr_num_param_inst(inst, 3);


            t_registros *registros = crear_registros();
            should_ptr(registros) not be null;
            if (!registros) {
                destruir_instruccion(inst);
                return;
            }

            setear_valor_registro(registros, REG_P0, 10);

            execute_basic_inst(inst, registros);

            uint32_t valor;
            obtener_valor_registro(registros, REG_P0, &valor);

            should_int(valor) be equal to(7);

            destruir_registros(registros);
            destruir_instruccion(inst);
        } end

        it("Ejecuta JNZ y salta cuando el registro es distinto de cero") {
            t_instruccion *inst = crear_instruccion(INST_JNZ, TYPE_BASIC);
            should_ptr(inst) not be null;
            if (!inst) return;

            agr_reg_param_inst(inst, REG_P0);
            agr_num_param_inst(inst, 8);

            t_registros *registros = crear_registros();
            should_ptr(registros) not be null;
            if (!registros) {
                destruir_instruccion(inst);
                return;
            }

            setear_valor_registro(registros, REG_P0, 1);

            execute_basic_inst(inst, registros);

            uint32_t pc;
            obtener_valor_registro(registros, REG_PC, &pc);

            should_int(pc) be equal to(8);

            destruir_registros(registros);
            destruir_instruccion(inst);
        } end

        it("Ejecuta JNZ y avanza el PC cuando el registro es cero") {
            t_instruccion *inst = crear_instruccion(INST_JNZ, TYPE_BASIC);
            should_ptr(inst) not be null;
            if (!inst) return;

            agr_reg_param_inst(inst, REG_P0);
            agr_num_param_inst(inst, 8);

            t_registros *registros = crear_registros();
            should_ptr(registros) not be null;
            if (!registros) {
                destruir_instruccion(inst);
                return;
            }

            setear_valor_registro(registros, REG_P0, 0);

            execute_basic_inst(inst, registros);

            uint32_t pc;
            obtener_valor_registro(registros, REG_PC, &pc);

            should_int(pc) be equal to(1);

            destruir_registros(registros);
            destruir_instruccion(inst);
        } end
    } end
}

