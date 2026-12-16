# Lists Vulkan layers registered on this PC (explicit layers, implicit layers, VULKAN_SDK) and looks for the Khronos validation layer manifest.
$ErrorActionPreference = 'Continue'
Write-Output ("VULKAN_SDK=" + $env:VULKAN_SDK)
Write-Output ("VK_LAYER_PATH=" + $env:VK_LAYER_PATH)
foreach ($k in 'HKLM:\SOFTWARE\Khronos\Vulkan\ExplicitLayers','HKCU:\SOFTWARE\Khronos\Vulkan\ExplicitLayers','HKLM:\SOFTWARE\Khronos\Vulkan\ImplicitLayers','HKCU:\SOFTWARE\Khronos\Vulkan\ImplicitLayers') {
  Write-Output ("--- " + $k)
  if (Test-Path $k) { (Get-Item $k).Property | ForEach-Object { Write-Output $_ } } else { Write-Output '(key absent)' }
}
foreach ($d in 'C:\VulkanSDK','C:\Program Files\VulkanSDK','C:\Windows\System32') {
  if (Test-Path $d) {
    Write-Output ("--- search " + $d)
    Get-ChildItem -Path $d -Recurse -Filter 'VkLayer_khronos_validation*' -ErrorAction SilentlyContinue | Select-Object -First 5 | ForEach-Object { Write-Output $_.FullName }
  } else { Write-Output ("(absent) " + $d) }
}
