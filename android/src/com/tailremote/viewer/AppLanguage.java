package com.tailremote.viewer;

import android.content.Context;
import android.content.res.Configuration;

import org.json.JSONObject;

import java.util.Locale;

/** The language the user chose in the settings of the app, or the one of the phone. */
final class AppLanguage {
    private AppLanguage() {}

    /** The chosen language code, or an empty string for the language of the phone. */
    static String chosen(Context context) {
        try {
            String settings = context.getSharedPreferences(MainActivity.PREFS_NAME, Context.MODE_PRIVATE)
                    .getString(MainActivity.KEY_SETTINGS, "{}");
            String language = new JSONObject(settings).optString("language", "");
            return "de".equals(language) || "en".equals(language) ? language : "";
        } catch (Exception e) {
            return "";
        }
    }

    static boolean isGerman(Context context) {
        String chosen = chosen(context);
        return (chosen.isEmpty() ? Locale.getDefault().getLanguage() : chosen).startsWith("de");
    }

    /** `context` with the texts of the chosen language. */
    static Context texts(Context context) {
        String chosen = chosen(context);
        if (chosen.isEmpty()) return context;
        Configuration config = new Configuration(context.getResources().getConfiguration());
        config.setLocale(new Locale(chosen));
        return context.createConfigurationContext(config);
    }
}
