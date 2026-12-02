package io.github.hhhxiao.bedrockmap;

import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import java.io.File;
import java.io.IOException;
import java.util.HashMap;
import java.util.Map;

public final class SafTreeIo {
    private SafTreeIo() {}

    /**
     * Resolves a SAF tree URI from the system external-storage provider to a
     * real filesystem path. Other providers (cloud, downloads) deliberately
     * return an empty string because they have no stable native path.
     */
    @SuppressWarnings("deprecation")
    public static String resolveTreePath(Context context, String source) {
        try {
            Uri tree = DocumentMetadata.grantedUri(context, source);
            if (!"com.android.externalstorage.documents".equals(tree.getAuthority())) return "";
            String documentId = DocumentsContract.getTreeDocumentId(tree);
            int separator = documentId.indexOf(':');
            if (separator < 0) return "";

            String volume = documentId.substring(0, separator);
            String relative = documentId.substring(separator + 1);
            File root;
            if ("primary".equalsIgnoreCase(volume)) {
                root = Environment.getExternalStorageDirectory();
            } else {
                root = new File("/storage/" + volume);
            }

            String canonicalRoot = root.getCanonicalPath();
            File resolved = relative.isEmpty() ? root : new File(root, relative);
            String canonicalPath = resolved.getCanonicalPath();
            if (!canonicalPath.equals(canonicalRoot)
                    && !canonicalPath.startsWith(canonicalRoot + File.separator)) {
                return "";
            }
            // Only map the URI here. Native code decides how the path is reached:
            // Android/data on API 30+ is invisible to this app but may be
            // reachable through Shizuku.
            return canonicalPath;
        } catch (Exception exception) {
            return "";
        }
    }

    // Called on a worker thread while the selected tree grant is active.
    // documentId, when non-empty, comes from entriesTree() and addresses the
    // entry directly; the tree URI still limits access to its descendants.
    public static String listTree(Context context, String source, String relative, String documentId) {
        try {
            Uri tree = DocumentMetadata.grantedUri(context, source);
            ChildDocument directory = resolveEntry(context, tree, relative, documentId);
            if (directory == null || !directory.directory) throw new IOException("The selected directory is unavailable.");
            StringBuilder result = new StringBuilder();
            for (String name : listChildren(context, tree, directory.documentId).keySet()) {
                if (result.length() > 0) result.append('\0');
                result.append(name);
            }
            return "OK:" + result;
        } catch (Exception exception) {
            return error(exception);
        }
    }

    /** One query for a directory: records of {document ID, name, is directory, size, modified seconds}. */
    public static String entriesTree(Context context, String source, String relative, String documentId) {
        try {
            Uri tree = DocumentMetadata.grantedUri(context, source);
            ChildDocument directory = resolveEntry(context, tree, relative, documentId);
            if (directory == null || !directory.directory) throw new IOException("The selected directory is unavailable.");
            StringBuilder result = new StringBuilder();
            for (Map.Entry<String, ChildDocument> child : listChildren(context, tree, directory.documentId).entrySet()) {
                ChildDocument entry = child.getValue();
                if (result.length() > 0) result.append('\0');
                result.append(entry.documentId).append('\0').append(child.getKey()).append('\0')
                        .append(entry.directory ? '1' : '0').append('\0').append(entry.size).append('\0')
                        .append(entry.modified);
            }
            return "OK:" + result;
        } catch (Exception exception) {
            return error(exception);
        }
    }

    public static String statTree(Context context, String source, String relative, String documentId) {
        try {
            Uri tree = DocumentMetadata.grantedUri(context, source);
            ChildDocument entry = resolveEntry(context, tree, relative, documentId);
            if (entry == null) return "MISSING";
            return "OK:" + (entry.directory ? "1" : "0") + "\0" + entry.size + "\0" + entry.modified;
        } catch (Exception exception) {
            return error(exception);
        }
    }

    public static String documentUri(Context context, String source, String relative, String documentId) {
        try {
            Uri tree = DocumentMetadata.grantedUri(context, source);
            // An ID from entriesTree() needs no lookup; opening a directory fails anyway.
            if (documentId != null && !documentId.isEmpty())
                return DocumentsContract.buildDocumentUriUsingTree(tree, documentId).toString();
            ChildDocument entry = resolveChild(context, tree, relative);
            if (entry == null || entry.directory) return "";
            return DocumentsContract.buildDocumentUriUsingTree(tree, entry.documentId).toString();
        } catch (Exception exception) {
            return "";
        }
    }

    private static String error(Exception exception) {
        String message = exception.getMessage();
        return "ERR:" + (message != null ? message : exception.getClass().getSimpleName());
    }

    private static final String[] DOCUMENT_COLUMNS = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME,
                                                      Document.COLUMN_MIME_TYPE, Document.COLUMN_SIZE,
                                                      Document.COLUMN_LAST_MODIFIED};

    private static final class ChildDocument {
        final String documentId;
        final boolean directory;
        final long size;
        /** Seconds since the Unix epoch. */
        final long modified;

        ChildDocument(String documentId, boolean directory, long size, long modified) {
            this.documentId = documentId;
            this.directory = directory;
            this.size = size;
            this.modified = modified;
        }

        /** Reads a row queried with DOCUMENT_COLUMNS. */
        static ChildDocument of(Cursor cursor) {
            return new ChildDocument(cursor.getString(0), Document.MIME_TYPE_DIR.equals(cursor.getString(2)),
                                     cursor.isNull(3) ? 0 : cursor.getLong(3),
                                     cursor.isNull(4) ? 0 : cursor.getLong(4) / 1000);
        }
    }

    private static Map<String, ChildDocument> listChildren(Context context, Uri tree, String parentId)
            throws IOException {
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, parentId);
        Map<String, ChildDocument> result = new HashMap<>();
        try (Cursor cursor = context.getContentResolver().query(children, DOCUMENT_COLUMNS, null, null, null)) {
            if (cursor == null) throw new IOException("Cannot list the selected directory.");
            while (cursor.moveToNext()) {
                String id = cursor.getString(0);
                String name = cursor.getString(1);
                if (id == null || name == null || name.isEmpty()) continue;
                if (result.put(name, ChildDocument.of(cursor)) != null)
                    throw new IOException("Duplicate document name: " + name);
            }
        }
        return result;
    }

    /** Metadata of one document, or null when the provider no longer has it. */
    private static ChildDocument queryDocument(Context context, Uri tree, String documentId) throws IOException {
        Uri document = DocumentsContract.buildDocumentUriUsingTree(tree, documentId);
        try (Cursor cursor = context.getContentResolver().query(document, DOCUMENT_COLUMNS, null, null, null)) {
            if (cursor == null) throw new IOException("Cannot read the selected document.");
            return cursor.moveToFirst() ? ChildDocument.of(cursor) : null;
        }
    }

    private static ChildDocument resolveEntry(Context context, Uri tree, String relative, String documentId)
            throws IOException {
        if (documentId != null && !documentId.isEmpty()) return queryDocument(context, tree, documentId);
        return resolveChild(context, tree, relative);
    }

    private static boolean validName(String name) {
        return !name.isEmpty() && !name.equals(".") && !name.equals("..")
                && name.indexOf('/') < 0 && name.indexOf('\\') < 0 && name.indexOf(':') < 0
                && name.indexOf('\0') < 0 && !name.endsWith(".") && !name.endsWith(" ");
    }

    private static String[] pathSegments(String relative) throws IOException {
        if (relative == null || relative.isEmpty()) throw new IOException("A destination name is required.");
        String[] segments = relative.split("/");
        for (String segment : segments) {
            if (!validName(segment)) throw new IOException("Invalid destination path: " + relative);
        }
        return segments;
    }

    private static ChildDocument resolveChild(Context context, Uri tree, String relative) throws IOException {
        String rootId = DocumentsContract.getTreeDocumentId(tree);
        if (relative == null || relative.isEmpty()) return queryDocument(context, tree, rootId);
        String currentId = rootId;
        ChildDocument entry = null;
        for (String segment : pathSegments(relative)) {
            entry = listChildren(context, tree, currentId).get(segment);
            if (entry == null) return null;
            currentId = entry.documentId;
        }
        return entry;
    }

}
