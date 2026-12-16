import { Button, Icon } from '@/presentation/components/common'
import type { ViewName } from '@/domain/types'

interface TopBarProps {
  activeView: ViewName
  devicesCount: number
  accountEmail: string
  onViewChange: (view: ViewName) => void
  onOpenAccount: () => void
}

export function TopBar({
  devicesCount,
  accountEmail,
  onViewChange,
  onOpenAccount,
}: TopBarProps) {
  return (
    <header className="lg:hidden flex items-center gap-3 px-4 py-3 border-b border-gray-800 bg-gray-950">
      <Button
        variant="ghost"
        className="flex items-center gap-2"
        onClick={() => onViewChange('devices')}
      >
        <span className="flex items-center justify-center w-8 h-8 rounded-xl bg-gray-800 border border-gray-700">
          <Icon name="MonitorSmartphone" size={20} />
        </span>
        <span className="font-bold text-lg text-white">DeUnic</span>
      </Button>
      <span className="flex items-center gap-2 ml-auto text-sm font-semibold text-gray-500 whitespace-nowrap">
        <Icon name="Wifi" size={13} />
        {devicesCount ? `${devicesCount} nearby` : 'LAN'}
      </span>
      <Button
        variant="ghost"
        size="sm"
        className="w-10 h-10 rounded-full"
        onClick={onOpenAccount}
        aria-label="Account settings"
      >
        {accountEmail ? (
          <span className="font-bold text-white">{accountEmail.charAt(0).toUpperCase()}</span>
        ) : (
          <Icon name="User" size={17} />
        )}
      </Button>
    </header>
  )
}