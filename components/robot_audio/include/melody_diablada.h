#pragma once
/* ============================================================
 * SECCIÓN: Compases 46 al 65 (Trompeta en Sib transpuesta)
 * ============================================================
 * Tonalidad: Mi Menor (1 sostenido: Fa#)
 * Compás: 6/8
 * Tempo: Negra con puntillo = 134 BPM (Corchea = ~150ms)
 * ============================================================ */
static const sound_note_t diablada_partitura[] = {
    // --- Compás 46 (Anacrusa, entrada) ---
    {659, 150}, // Mi (Corchea)
    {698, 150}, // Fa# (Corchea)
    
    // --- Compás 47 ---
    {784, 450}, // Sol (Negra con puntillo)
    {659, 150}, // Mi (Corchea)
    {587, 150}, // Re (Corchea)
    {523, 450}, // Do (Negra con puntillo)
    
    // --- Compás 48 ---
    {587, 150}, // Re (Corchea)
    {659, 150}, // Mi (Corchea)
    {698, 150}, // Fa# (Corchea)
    {659, 450}, // Mi (Negra con puntillo)
    {587, 150}, // Re (Corchea)
    
    // --- Compás 49 ---
    {523, 150}, // Do (Corchea)
    {587, 150}, // Re (Corchea)
    {659, 150}, // Mi (Corchea)
    {587, 450}, // Re (Negra con puntillo)
    {523, 150}, // Do (Corchea)
    
    // --- Compás 50 ---
    {440, 300}, // La (Negra)
    {523, 300}, // Do (Negra)
    {440, 600}, // La (Blanca) -> Final de la sección
    {0, 300},   // Silencio (Respiro)

    // --- Compás 51 (Repetición del tema) ---
    {659, 150}, // Mi
    {698, 150}, // Fa#
    
    // --- Compás 52 ---
    {784, 450}, // Sol
    {659, 150}, // Mi
    {587, 150}, // Re
    {523, 450}, // Do
    
    // --- Compás 53 ---
    {587, 150}, // Re
    {659, 150}, // Mi
    {698, 150}, // Fa#
    {659, 450}, // Mi
    {587, 150}, // Re
    
    // --- Compás 54 ---
    {523, 150}, // Do
    {587, 150}, // Re
    {659, 150}, // Mi
    {784, 450}, // Sol (Sube un poco más)
    {659, 150}, // Mi
    
    // --- Compás 55 ---
    {698, 150}, // Fa#
    {784, 150}, // Sol
    {880, 450}, // La (Nota más aguda de la sección)
    {784, 150}, // Sol
    {659, 150}, // Mi
    
    // --- Compás 56 ---
    {587, 150}, // Re
    {659, 150}, // Mi
    {587, 150}, // Re
    {523, 600}, // Do (Blanca, cierre de la frase)
    
    {0, 300}    // Silencio final
};