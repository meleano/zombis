# ProGuard rules for Hordas Zombis (keep JNI native entrypoints)
-keep class com.hordaszombis.game.NativeBridge {
    native <methods>;
}
