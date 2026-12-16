import { Button, Icon, type IconName } from '@/presentation/components/common'
import type { ViewName } from '@/domain/types'

interface BottomNavProps {
  activeView: ViewName
  devicesCount: number
  selectedItemsCount: number
  attentionCount: number
  activeTransferCount: number
  isAndroid: boolean
  onViewChange: (view: ViewName) => void
}

export function BottomNav({
  activeView,
  devicesCount,
  selectedItemsCount,
  attentionCount,
  activeTransferCount,
  isAndroid,
  onViewChange,
}: BottomNavProps) {
  const navItems = [
    { id: 'devices', label: 'Devices', icon: 'MonitorSmartphone', count: devicesCount },
    { id: 'send', label: 'Send', icon: 'Send', count: selectedItemsCount },
    { id: 'receive', label: 'Receive', icon: 'Upload', count: attentionCount },
    { id: 'transfers', label: 'Transfers', icon: 'RefreshCw', count: activeTransferCount },
    ...(isAndroid ? [{ id: 'gallery', label: 'Gallery', icon: 'Images', count: 0 }] : []),
    { id: 'settings', label: 'Settings', icon: 'Settings', count: 0 },
  ] as const

  const columnCount = isAndroid ? 6 : 5

  return (
    <nav
      className="lg:hidden fixed bottom-0 left-0 right-0 z-40 grid gap-1 px-2 pb-safe py-2 bg-gray-950 border-t border-gray-800"
      style={{ gridTemplateColumns: `repeat(${columnCount}, 1fr)` }}
      aria-label="File sharing"
    >
      {navItems.map((item) => (
        <Button
          key={item.id}
          variant={activeView === item.id ? 'primary' : 'ghost'}
          className="flex flex-col items-center justify-center gap-1 px-1 py-2 min-h-[54px] rounded-xl"
          onClick={() => onViewChange(item.id as ViewName)}
        >
          <Icon name={item.icon as IconName} size={19} />
          <span className="text-xs font-semibold truncate max-w-full">{item.label}</span>
          {item.count > 0 && (
            <span className="absolute -top-1 -right-1 px-1.5 py-0.5 text-[10px] font-bold bg-white text-black rounded-full min-w-[17px] text-center">
              {item.count}
            </span>
          )}
        </Button>
      ))}
    </nav>
  )
}