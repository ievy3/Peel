// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.app.Service;
import android.content.Intent;
import android.os.Binder;
import android.os.IBinder;

/** Bound by the visible Activity, so that Android keeps the process with the shell scripts. */
public class HostService extends Service {
    @Override public IBinder onBind(Intent intent) { return new Binder(); }
}
