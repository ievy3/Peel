// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

/** A running game with its pause menu. */
public class GameActivity extends PanelActivity {
    @Override String library() { return "peel_game"; }
    @Override boolean game() { return true; }
}
