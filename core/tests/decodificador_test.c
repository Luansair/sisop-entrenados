#include <cspecs/cspec.h>
#include <decodificador.h>

context(decodificador) {
    describe("decodificar_instruccion") {
        it("Decodifica una instrucción NOOP que no tiene parámetros") {
            char *linea = "NOOP";
            t_instruccion inst = decodificar_instruccion(linea);

            should_int(inst.nombre) be equal to(INST_NOOP);
            should_int(inst.cant_parametros) be equal to(0);
        } end

        it("Decodifica una instrucción SET cuyo segundo parámetro es un número") {
            char *linea = "SET P0 42";
            t_instruccion inst = decodificar_instruccion(linea);

            should_int(inst.nombre) be equal to(INST_SET);
            should_int(inst.cant_parametros) be equal to(2);
            should_int(inst.parametros[0].tipo) be equal to(PARAM_REG);
            should_int(inst.parametros[0].value.nombre_reg) be equal to(REG_P0);
            should_int(inst.parametros[1].tipo) be equal to(PARAM_NUMBER);
            if (inst.parametros[1].tipo != PARAM_NUMBER) return;
            should_int(inst.parametros[1].value.numero) be equal to(42);
        } end

        it("Decodifica una Syscall INIT_JOB cuyo parámetro es un string") {
            char *linea = "INIT_JOB pruebas";
            t_instruccion inst = decodificar_instruccion(linea);

            should_int(inst.nombre) be equal to(INST_INIT_JOB);
            should_int(inst.cant_parametros) be equal to(1);
            should_int(inst.parametros[0].tipo) be equal to(PARAM_STR);
            if (inst.parametros[0].tipo != PARAM_STR) return;
            should_string(inst.parametros[0].value.str) be equal to("pruebas");
        } end
    } end
}
