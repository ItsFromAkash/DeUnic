import { Icon } from '@/presentation/components/common'

interface PairingBannerProps {
  pairing: {
    peerName: string
    code: string
  }
}

export function PairingBanner({ pairing }: PairingBannerProps) {
  return (
    <div className="flex items-center gap-3 p-4 mb-4 border border-white/25 rounded-xl bg-gray-900/50" role="status">
      <Icon name="ShieldCheck" size={20} className="flex-shrink-0" />
      <div className="min-w-0">
        <strong className="text-white block">
          Pairing code for &quot;{pairing.peerName}&quot;:{' '}
          <span className="font-mono text-lg font-bold tracking-widest">{pairing.code}</span>
        </strong>
        <small className="text-gray-500">Only accept if the other device shows this same code.</small>
      </div>
    </div>
  )
}