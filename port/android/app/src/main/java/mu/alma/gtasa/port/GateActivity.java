package mu.alma.gtasa.port;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

import java.io.File;

/**
 * Checks the two things the port cannot ship or do itself: the player's own
 * game files and access to the folder that holds them. When both are ready it
 * starts SDLActivity, which loads libSDL2.so and libmain.so.
 */
public class GateActivity extends Activity {
    public static final String GAME_DIR = "/storage/emulated/0/GTA-SA";

    private static final int REQUEST_STORAGE = 1;

    private AlertDialog dialog;
    private boolean askedStorage;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }

    @Override
    protected void onResume() {
        super.onResume();
        check();
    }

    @Override
    protected void onPause() {
        super.onPause();
        dismissDialog();
    }

    private void check() {
        if (gameFilesPresent() && hasStorageAccess()) {
            dismissDialog();
            startActivity(new Intent(this, SDLActivity.class));
            finish();
            return;
        }
        if (!hasStorageAccess()) {
            showStorageDialog();
        } else {
            showFilesDialog();
        }
    }

    private void dismissDialog() {
        if (dialog != null) {
            dialog.dismiss();
            dialog = null;
        }
    }

    private boolean hasStorageAccess() {
        if (Build.VERSION.SDK_INT >= 30) {
            return Environment.isExternalStorageManager();
        }
        return checkSelfPermission(Manifest.permission.READ_EXTERNAL_STORAGE)
                == PackageManager.PERMISSION_GRANTED;
    }

    private boolean gameFilesPresent() {
        return new File(GAME_DIR, "models/gta3.img").isFile()
                && new File(GAME_DIR, "data/gta.dat").isFile();
    }

    private void showStorageDialog() {
        if (dialog != null) {
            return;
        }
        if (Build.VERSION.SDK_INT < 30) {
            if (!askedStorage) {
                askedStorage = true;
                requestPermissions(new String[]{Manifest.permission.READ_EXTERNAL_STORAGE}, REQUEST_STORAGE);
            } else {
                showAppSettingsDialog();
            }
            return;
        }
        dialog = new AlertDialog.Builder(this)
                .setTitle("Storage access")
                .setMessage("GTA SA Port reads your own game files from:\n\n" + GAME_DIR
                        + "\n\nAndroid needs \"All files access\" for that folder.")
                .setPositiveButton("Grant", (d, w) -> {
                    dialog = null;
                    Intent intent = new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION);
                    intent.setData(Uri.parse("package:" + getPackageName()));
                    try {
                        startActivity(intent);
                    } catch (Exception e) {
                        // some builds have only the global list
                        startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
                    }
                })
                .setNegativeButton("Exit", (d, w) -> {
                    dialog = null;
                    finish();
                })
                .setCancelable(false)
                .show();
    }

    private void showAppSettingsDialog() {
        dialog = new AlertDialog.Builder(this)
                .setTitle("Storage access")
                .setMessage("Allow storage access for GTA SA Port in the app settings, then come back.")
                .setPositiveButton("Open settings", (d, w) -> {
                    dialog = null;
                    Intent intent = new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS);
                    intent.setData(Uri.parse("package:" + getPackageName()));
                    startActivity(intent);
                })
                .setNegativeButton("Exit", (d, w) -> {
                    dialog = null;
                    finish();
                })
                .setCancelable(false)
                .show();
    }

    private void showFilesDialog() {
        if (dialog != null) {
            return;
        }
        dialog = new AlertDialog.Builder(this)
                .setTitle("Game files needed")
                .setMessage("GTA SA Port does not include the game.\n\n"
                        + "Copy your own GTA San Andreas PC files into:\n\n" + GAME_DIR
                        + "\n\nThe folder must contain models/, data/, audio/, anim/, text/ and movies/ "
                        + "(at least models/gta3.img and data/gta.dat).\n\n"
                        + "Use a USB cable from a PC or a file manager, then tap Recheck.")
                .setPositiveButton("Recheck", (d, w) -> {
                    dialog = null;
                    check();
                })
                .setNegativeButton("Exit", (d, w) -> {
                    dialog = null;
                    finish();
                })
                .setCancelable(false)
                .show();
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] results) {
        super.onRequestPermissionsResult(requestCode, permissions, results);
        if (requestCode == REQUEST_STORAGE) {
            check();
        }
    }
}
