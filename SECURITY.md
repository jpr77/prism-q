# Seguridad — PRISM Q

## Informar de un problema
Mientras el repositorio sea privado, escribe directamente al propietario. Si se hace público, usa
**Security → Report a vulnerability** (GitHub Private Vulnerability Reporting, que el propietario debe activar
en los ajustes). No publiques detalles en un issue abierto. No incluyas credenciales, audio de clientes
ni datos personales en el informe.

## Qué protege el repositorio
- **Búsqueda automática de secretos** (`.github/workflows/secret-scan.yml`). Se ejecuta en cada push, en cada PR
  y una vez por semana. Usa gitleaks y TruffleHog sobre el historial completo, sin verificar contra servicios
  externos y sin imprimir valores.
- **Permisos mínimos en GitHub Actions.**
  - `permissions: contents: read` en todos los workflows.
  - `persist-credentials: false` en todos los checkouts.
  - Ningún secreto del repositorio en uso.
- **Dependencias fijadas.**
  - Acciones fijadas por SHA de commit.
  - JUCE verificado por SHA (`tools/ci/fetch_juce.sh`).
  - pluginval en versión fija, con el SHA-256 comprobado contra el digest de GitHub.
  - NumPy y SciPy fijados en `tools/validation/requirements.txt`.
  - El verificador de Synkopa compilado desde un commit fijo.
- **`.gitignore`** excluye claves, certificados, perfiles de firma, `.env`, archivos de depuración (`.pdb`,
  `.dSYM`), registros, compilaciones y paquetes.
- **Binarios auditados en cada compilación** (`tools/audit/audit_binaries.py`). La auditoría busca:
  - secretos, correos y rutas de usuario;
  - dependencias inesperadas e importaciones de red;
  - que el commit de origen esté incrustado.

  Las rutas de compilación se reescriben con `-ffile-prefix-map` y `/PDBALTPATH`.

## Si se filtra una credencial
1. **Revócala o rótala de inmediato** en el servicio que la emitió. Borrarla del repositorio no basta: el
   historial y los forks la conservan.
2. Solo después, y con autorización del propietario, se valorará reescribir el historial.

## Reglas para quien contribuya
- Nunca subas `.env`, claves, certificados, perfiles de aprovisionamiento ni tokens.
- El plugin no debe acceder a la red, lanzar procesos ni leer archivos ajenos al host (ver `PRIVACY.md`).
- Nada de telemetría.
- Las reglas de tiempo real están en `CLAUDE.md`.
