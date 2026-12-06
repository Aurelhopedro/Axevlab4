    // ── Lancar motor nativo (NativeRaylibActivity + raylib) ───────────────────
    private void launchEngine(String dataDir) {
        mainHandler.post(() -> {
            setLoadingMessage("A carregar motor\u2026");

            // Verificar se os assets existem antes de lancar
            java.io.File shadersDir = new java.io.File(dataDir, "assets/shaders");
            java.io.File fontsDir   = new java.io.File(dataDir, "assets/fonts");
            java.io.File contentDir = new java.io.File(dataDir, "assets/content");
            Log.i(TAG, "dataDir=" + dataDir);
            Log.i(TAG, "shaders existe: " + shadersDir.exists());
            Log.i(TAG, "fonts existe: "   + fontsDir.exists());
            Log.i(TAG, "content existe: " + contentDir.exists());

            Intent intent = new Intent(this, NativeRaylibActivity.class);
            intent.putExtra("MICROCOSM_DATA_DIR", dataDir);
            Log.i(TAG, "A lancar NativeRaylibActivity...");
            startActivity(intent);
            finish();
        });
    }