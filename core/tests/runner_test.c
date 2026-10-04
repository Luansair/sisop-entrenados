#include <cspecs/cspec.h>
#include <runner.h>

context(runner) {
    describe("ejecutar_instruccion") {
        it("Ejecuta una instrucción NOOP que solo actualiza el PC") {
            t_instruccion inst = {.nombre = INST_NOOP, .cant_parametros = 0};
            t_registros *registros = crear_registros();

            should_ptr(registros) not be null;
            if (!registros) return;

            ejecutar_instruccion(&inst, registros);

            uint32_t pc_value;
            int res = obtener_valor_registro(registros, REG_PC, &pc_value);

            should_int(res) be equal to(0);
            should_int(pc_value) be equal to(1);

            destruir_registros(registros);
        } end

        it("Ejecuta una instrucción SET y se chequea el registro modificado") {
            // ARRANGE
            t_instruccion inst = {.nombre = INST_SET, .cant_parametros = 2};
            inst.parametros[0].tipo = PARAM_REG;
            inst.parametros[0].value.nombre_reg = REG_P0;
            inst.parametros[1].tipo = PARAM_NUMBER;
            inst.parametros[1].value.numero = 42;

            t_registros *registros = crear_registros();

            should_ptr(registros) not be null;
            if (!registros) return;
            
            // ACT
            ejecutar_instruccion(&inst, registros);

            // ASSERT
            uint32_t reg_value;
            int res = obtener_valor_registro(registros, REG_P0, &reg_value);

            should_int(res) be equal to(0);
            should_int(reg_value) be equal to(42);

            destruir_registros(registros);
        } end
    } end
}
