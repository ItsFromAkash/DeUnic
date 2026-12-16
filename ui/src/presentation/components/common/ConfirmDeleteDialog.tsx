import { Button } from '@/presentation/components/common'

interface ConfirmDeleteDialogProps {
  count: number
  onConfirm: () => void
  onCancel: () => void
  deleting: boolean
}

export function ConfirmDeleteDialog({
  count,
  onConfirm,
  onCancel,
  deleting,
}: ConfirmDeleteDialogProps) {
  return (
    <div className="fixed inset-0 z-50 flex items-center justify-center p-4 bg-black/78 overflow-y-auto" role="dialog" aria-modal="true" aria-label="Confirm permanent deletion">
      <div className="w-full max-w-sm bg-gray-950 border border-gray-800 rounded-2xl p-6">
        <h2 className="text-lg font-semibold text-white mb-2">Remove downloaded files?</h2>
        <p className="text-gray-500 text-sm mb-6">
          {count} file(s) will be permanently deleted from DeUnic. This cannot be undone.
        </p>
        <div className="flex flex-wrap justify-end gap-3">
          <Button variant="ghost" onClick={onCancel} disabled={deleting}>
            Cancel
          </Button>
          <Button variant="primary" onClick={onConfirm} disabled={deleting} className="bg-red-500 hover:bg-red-400">
            {deleting ? 'Removing…' : 'Delete permanently'}
          </Button>
        </div>
      </div>
    </div>
  )
}