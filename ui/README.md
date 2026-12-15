# DeUnic React UI

This folder contains the shared React + TypeScript interface. Login requests are
sent to the native C++ core through `src/bridge.ts`.

From the project root:

```bash
npm --prefix ui ci
npm --prefix ui run dev
npm --prefix ui run build
```

The generated `dist/` folder is loaded by the native shells. See the root
[README.md](../README.md) for native and C++ build instructions.
