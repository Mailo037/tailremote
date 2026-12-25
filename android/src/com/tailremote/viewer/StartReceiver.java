package com.tailremote.viewer;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

/** Waits for approval prompts again after a restart of the phone or an update of the app. */
public class StartReceiver extends BroadcastReceiver {
    @Override
    public void onReceive(Context context, Intent intent) {
        String action = intent.getAction();
        if (Intent.ACTION_BOOT_COMPLETED.equals(action) || Intent.ACTION_MY_PACKAGE_REPLACED.equals(action)) {
            PromptService.sync(context);
        }
    }
}
