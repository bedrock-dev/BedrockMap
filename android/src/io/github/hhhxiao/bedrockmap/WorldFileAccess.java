package io.github.hhhxiao.bedrockmap;

import android.os.ParcelFileDescriptor;
import android.os.RemoteException;
import android.system.OsConstants;

import java.io.IOException;

/**
 * Native bridge to the privileged file service hosted by Shizuku.
 * Called only from native worker threads; Shizuku returns null on the main
 * looper and never requests authorization itself.
 */
public final class WorldFileAccess {
    private static final String TAG = "BedrockMapFiles";
    private WorldFileAccess() {}

    /** Layout of IWorldFiles.stat(): {status, st_mode, st_size, st_mtime, st_uid, st_gid}. */
    private static long[] failedStat(int errno) { return new long[] {-errno, 0, 0, 0, -1, -1}; }

    /** Layout of IWorldFiles.directoryStats(): {status, total_size, latest_mtime}. */
    private static long[] failedDirectoryStats(int errno) { return new long[] {-errno, 0, 0}; }

    private static IWorldFiles service() { return ShizukuPermission.files(); }

    public static boolean available() { return service() != null; }

    /** Returns an owned descriptor, or a negated errno. */
    public static int open(String path, int flags, int mode) {
        IWorldFiles files = service();
        if (files == null) return -OsConstants.ENOSYS;
        int[] error = {0};
        try (ParcelFileDescriptor descriptor = files.open(path, flags, mode, error)) {
            if (descriptor == null) return error[0] > 0 ? -error[0] : -OsConstants.EIO;
            return descriptor.detachFd();
        } catch (RemoteException | IOException | RuntimeException exception) {
            AppLog.w(TAG, "Cannot open file: " + path, exception);
            return -OsConstants.EIO;
        }
    }

    public static long[] stat(String path) {
        IWorldFiles files = service();
        if (files == null) return failedStat(OsConstants.ENOSYS);
        try {
            long[] result = files.stat(path);
            return result != null ? result : failedStat(OsConstants.EIO);
        } catch (RemoteException | RuntimeException exception) {
            return failedStat(OsConstants.EIO);
        }
    }

    public static String[] list(String path, int[] error) {
        IWorldFiles files = service();
        if (files == null) {
            error[0] = OsConstants.ENOSYS;
            return null;
        }
        try {
            return files.list(path, error);
        } catch (RemoteException | RuntimeException exception) {
            AppLog.w(TAG, "Cannot list directory: " + path, exception);
            error[0] = OsConstants.EIO;
            return null;
        }
    }

    public static long[] directoryStats(String path) {
        IWorldFiles files = service();
        if (files == null) return failedDirectoryStats(OsConstants.ENOSYS);
        try {
            long[] result = files.directoryStats(path);
            return result != null ? result : failedDirectoryStats(OsConstants.EIO);
        } catch (RemoteException | RuntimeException exception) {
            return failedDirectoryStats(OsConstants.EIO);
        }
    }

    public static int mkdir(String path, int mode) {
        IWorldFiles files = service();
        if (files == null) return -OsConstants.ENOSYS;
        try {
            return files.mkdir(path, mode);
        } catch (RemoteException | RuntimeException exception) {
            return -OsConstants.EIO;
        }
    }

    public static int rename(String from, String to) {
        IWorldFiles files = service();
        if (files == null) return -OsConstants.ENOSYS;
        try {
            return files.rename(from, to);
        } catch (RemoteException | RuntimeException exception) {
            return -OsConstants.EIO;
        }
    }

    public static int remove(String path) {
        IWorldFiles files = service();
        if (files == null) return -OsConstants.ENOSYS;
        try {
            return files.remove(path);
        } catch (RemoteException | RuntimeException exception) {
            return -OsConstants.EIO;
        }
    }
}
