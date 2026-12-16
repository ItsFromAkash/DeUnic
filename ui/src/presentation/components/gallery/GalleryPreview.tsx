import { GalleryFile } from '@/domain/entities'
import { Button, Icon } from '@/presentation/components/common'

interface GalleryPreviewProps {
  file: GalleryFile
  previewText: { text: string; truncated: boolean } | null
  previewTextLoading: boolean
  previewSaveMessage: string
  videoBlobUrl: string | null
  savingGallery: boolean
  deletingGallery: boolean
  onSave: (path: string) => void
  onDelete: (path: string) => void
  onClose: () => void
}

export function GalleryPreview({
  file,
  previewText,
  previewTextLoading,
  previewSaveMessage,
  videoBlobUrl,
  savingGallery,
  deletingGallery,
  onSave,
  onDelete,
  onClose,
}: GalleryPreviewProps) {
  const isTextLike = file.mime.startsWith('text/') || file.mime === 'application/json'

  return (
    <div className="fixed inset-0 z-50 flex items-center justify-center p-4 bg-black/80 overflow-y-auto" role="dialog" aria-modal="true" aria-label={`Preview of ${file.name}`}>
      <div className="w-full max-w-2xl max-h-[calc(100vh-32px)] overflow-y-auto bg-gray-950 border border-gray-800 rounded-2xl p-6">
        <div className="flex items-start justify-between gap-4 mb-4">
          <div className="min-w-0">
            <strong className="block text-white truncate" title={file.name}>{file.name}</strong>
            <small className="text-gray-500">
              {formatBytes(file.size)}{file.modifiedMs ? ` · ${formatDate(file.modifiedMs)}` : ''}
            </small>
          </div>
          <button onClick={onClose} className="flex items-center justify-center flex-shrink-0 w-9 h-9 rounded-full border border-gray-700 bg-gray-800 text-gray-300 hover:bg-gray-700 transition-colors" aria-label="Close preview">
            <Icon name="X" size={18} />
          </button>
        </div>

        <div className="flex flex-col items-center gap-4 mb-4">
          {file.category === 'image' && (
            <img src={getPreviewUrl(file.path)} alt={file.name} className="max-w-full max-h-[60vh] rounded-xl" />
          )}
          {file.category === 'video' && file.size > 64 * 1024 * 1024 && (
            <div className="flex flex-col items-center gap-3 text-center text-gray-500 p-8">
              <Icon name="Film" size={34} />
              <p>This video is too large to preview here. Save it to this device to watch it.</p>
            </div>
          )}
          {file.category === 'video' && file.size <= 64 * 1024 * 1024 && (
            videoBlobUrl ? (
              <video src={videoBlobUrl} controls playsInline preload="auto" poster={file.thumb || undefined} className="w-full max-h-[60vh] rounded-xl bg-black" />
            ) : (
              <p className="text-gray-500">Loading video…</p>
            )
          )}
          {file.category === 'document' && isTextLike && (
            previewTextLoading ? (
              <p className="text-gray-500">Loading preview…</p>
            ) : (
              <pre className="w-full max-h-[50vh] overflow-auto p-4 bg-gray-900 border border-gray-800 rounded-xl text-white text-sm leading-relaxed whitespace-pre-wrap break-words">
                {previewText?.text ?? ''}
              </pre>
            )
          )}
          {file.category === 'document' && file.mime === 'application/pdf' && (
            <iframe src={getPreviewUrl(file.path)} title={file.name} className="w-full h-[55vh] rounded-xl bg-white border-0" />
          )}
          {file.category === 'document' && !isTextLike && file.mime !== 'application/pdf' && (
            <div className="flex flex-col items-center gap-3 text-center text-gray-500 p-8">
              <Icon name="FileText" size={34} />
              <p>No preview is available for this file type. Save it to this device to open it.</p>
            </div>
          )}
          {file.category === 'other' && (
            <div className="flex flex-col items-center gap-3 text-center text-gray-500 p-8">
              <Icon name="File" size={34} />
              <p>No preview is available for this file type. Save it to this device to open it.</p>
            </div>
          )}
        </div>

        {previewText?.truncated && (
          <p className="text-sm text-gray-500 mb-2">Preview truncated. Save the file to this device to see all of it.</p>
        )}

        {previewSaveMessage && <p className="text-sm text-gray-500 mb-2" role="status">{previewSaveMessage}</p>}

        <div className="flex flex-wrap justify-end gap-3">
          <Button
            variant="mini"
            size="sm"
            leftIcon={<Icon name="Save" size={14} />}
            onClick={() => onSave(file.path)}
            disabled={savingGallery}
          >
            {savingGallery ? 'Saving…' : 'Save to device'}
          </Button>
          <Button
            variant="ghost"
            size="sm"
            leftIcon={<Icon name="Trash2" size={14} />}
            onClick={() => onDelete(file.path)}
            disabled={deletingGallery}
            className="text-red-400 hover:text-red-300"
          >
            Remove
          </Button>
          <Button variant="ghost" size="sm" onClick={onClose}>
            Close
          </Button>
        </div>
      </div>
    </div>
  )
}

function formatBytes(bytes: number): string {
  if (!bytes || !Number.isFinite(bytes)) return '0 B'
  const units = ['B', 'KB', 'MB', 'GB', 'TB']
  const index = Math.min(Math.floor(Math.log(bytes) / Math.log(1024)), units.length - 1)
  return `${(bytes / 1024 ** index).toFixed(index ? 1 : 0)} ${units[index]}`
}

function formatDate(ms: number): string {
  if (!ms) return ''
  return new Date(ms).toLocaleDateString()
}

function getPreviewUrl(relativePath: string): string {
  const encoded = relativePath
    .split('/')
    .filter((segment) => segment.length > 0)
    .map((segment) => encodeURIComponent(segment))
    .join('/')
  return `https://appassets.androidplatform.net/received/${encoded}`
}