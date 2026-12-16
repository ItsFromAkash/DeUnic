interface MessageDisplayProps {
  message: string
}

export function MessageDisplay({ message }: MessageDisplayProps) {
  if (!message) return null

  return (
    <p className="mb-4 p-3 border border-gray-800 rounded-xl bg-gray-900/50 text-gray-400 text-sm leading-relaxed break-words" role="status">
      {message}
    </p>
  )
}