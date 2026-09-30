#include <cspecs/cspec.h>
#include <decodificador.h>

context(decodificador) {
    describe("decodificar_instruccion") {
        it("Decodes a simple instruction with no parameters") {
            const char *linea = "NOOP";
            t_instruccion inst = decodificar_instruccion(linea);

            should_int(inst.name) be equal to(INST_NOOP);
            should_int(inst.cant_parametros) be equal to(0);
        } end

        it("Decodes a SET instruction with a number as the second parameter") {
            const char *linea = "SET P0 42";
            t_instruccion inst = decodificar_instruccion(linea);

            should_int(inst.name) be equal to(INST_SET);
            should_int(inst.cant_parametros) be equal to(2);
            should_int(inst.parametros[0].tipo) be equal to(PARAM_REG);
            should_int(inst.parametros[0].value.nombre_reg) be equal to(REG_P0);
            should_int(inst.parametros[1].tipo) be equal to(PARAM_NUMBER);
            should_int(inst.parametros[1].value.numero) be equal to(42);
        } end

        it("Decodes a INIT_JOB instruction with a string parameter") {
            const char *linea = "INIT_JOB pruebas";
            t_instruccion inst = decodificar_instruccion(linea);

            should_int(inst.name) be equal to(INST_INIT_JOB);
            should_int(inst.cant_parametros) be equal to(1);
            should_int(inst.parametros[0].tipo) be equal to(PARAM_STR);
            should_string(inst.parametros[0].value.str) be equal to("pruebas");
        } end
    } end
}
