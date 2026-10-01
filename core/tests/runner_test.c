#include <cspecs/cspec.h>
#include <runner.h>

context(runner) {
    describe("ejecutar_instruccion") {
        it("Ejecuta una instrucción NOOP que solo actualiza el PC") {
            t_instruccion inst = {.nombre = INST_NOOP, .cant_parametros = 0};
            t_registros registros; 
            inicializar_registros(&registros);

            ejecutar_instruccion(&inst, &registros);

            should_int(obtener_valor_registro(&registros, REG_PC)) be equal to(1);
        } end

        it("Ejecuta una instrucción SET y se chequea el registro modificado") {
            t_instruccion inst = {.nombre = INST_SET, .cant_parametros = 2};
            inst.parametros[0].tipo = PARAM_REG;
            inst.parametros[0].value.nombre_reg = REG_P0;
            inst.parametros[1].tipo = PARAM_NUMBER;
            inst.parametros[1].value.numero = 42;

            t_registros registros;
            inicializar_registros(&registros);

            ejecutar_instruccion(&inst, &registros);

            should_int(obtener_valor_registro(&registros, REG_P0)) be equal to(42);
        } end
    } end
}
