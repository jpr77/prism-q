# PRISM Master — especificación (borrador inicial, 11-12-2026)

**Estado:** no implementado (fases 13–15). El alcance aprobado está en `MASTER_SPEC.md` §9–10. Lo que falta frente a
Ozone 12 Advanced, en `OZONE_GAP_ANALYSIS.md`.

**Identidad propia:**
- target y binarios separados de PRISM Q;
- nuevo código de plugin, que se definirá en la fase 13 (no se reutiliza `Prq1`).

**Orden de construcción previsto:**
1. Fase 13, Essential:
   - medidores BS.1770/R128 en tiempo real, validados con las señales de EBU Tech 3341/3342;
   - limitador true peak con lookahead y oversampling;
   - EQ (de PRISM Core);
   - compresor de banda ancha y multibanda con reconstrucción verificada;
   - imagen estéreo;
   - dithering TPDF.
2. Fase 13B: transientes, spectral mastering, control de graves, carácter y clipper.
3. Fase 14: Analyze & Master con tres cadenas A/B/C, Quick/Full Song y destinos configurables.

**Criterios de aceptación iniciales** (por fijar en detalle antes de implementar cada módulo):
- true peak dentro de la tolerancia frente a un medidor independiente;
- LUFS conforme a BS.1770 (error ≤ 0,1 LU);
- neutralidad bit a bit con los módulos desactivados.
