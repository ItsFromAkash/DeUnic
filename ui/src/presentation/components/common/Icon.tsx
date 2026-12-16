import {
  AlertTriangle,
  ArrowDownToLine,
  ArrowRight,
  ArrowUpFromLine,
  Ban,
  Check,
  CheckCircle2,
  ChevronRight,
  Eye,
  EyeOff,
  File,
  FileText,
  Film,
  Folder,
  Images,
  Laptop,
  LockKeyhole,
  LogOut,
  MonitorSmartphone,
  Plus,
  RefreshCw,
  RotateCcw,
  Save,
  Search,
  Send,
  Settings,
  ShieldCheck,
  Smartphone,
  Trash2,
  Unlock,
  Upload,
  User,
  Wifi,
  X,
} from 'lucide-react'
import type { LucideIcon, LucideProps } from 'lucide-react'
import { forwardRef } from 'react'

export type IconName =
  | 'AlertTriangle'
  | 'ArrowDownToLine'
  | 'ArrowRight'
  | 'ArrowUpFromLine'
  | 'Ban'
  | 'Check'
  | 'CheckCircle2'
  | 'ChevronRight'
  | 'Eye'
  | 'EyeOff'
  | 'File'
  | 'FileText'
  | 'Film'
  | 'Folder'
  | 'Images'
  | 'Laptop'
  | 'LockKeyhole'
  | 'LogOut'
  | 'MonitorSmartphone'
  | 'Plus'
  | 'RefreshCw'
  | 'RotateCcw'
  | 'Save'
  | 'Search'
  | 'Send'
  | 'Settings'
  | 'ShieldCheck'
  | 'Smartphone'
  | 'Trash2'
  | 'Unlock'
  | 'Upload'
  | 'User'
  | 'Wifi'
  | 'X'

const iconMap: Record<IconName, LucideIcon> = {
  AlertTriangle,
  ArrowDownToLine,
  ArrowRight,
  ArrowUpFromLine,
  Ban,
  Check,
  CheckCircle2,
  ChevronRight,
  Eye,
  EyeOff,
  File,
  FileText,
  Film,
  Folder,
  Images,
  Laptop,
  LockKeyhole,
  LogOut,
  MonitorSmartphone,
  Plus,
  RefreshCw,
  RotateCcw,
  Save,
  Search,
  Send,
  Settings,
  ShieldCheck,
  Smartphone,
  Trash2,
  Unlock,
  Upload,
  User,
  Wifi,
  X,
}

interface IconProps extends Omit<LucideProps, 'ref'> {
  name: IconName
  size?: number
  className?: string
}

export const Icon = forwardRef<SVGSVGElement, IconProps>(({ name, size = 18, className = '', ...props }, ref) => {
  const IconComponent = iconMap[name]
  if (!IconComponent) {
    console.warn(`Icon ${name} not found`)
    return null
  }
  return <IconComponent ref={ref} size={size} className={className} {...props} />
})

Icon.displayName = 'Icon'