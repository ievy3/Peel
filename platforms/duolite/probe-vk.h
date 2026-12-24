// SPDX-License-Identifier: GPL-3.0-or-later
// Local headless libretro Vulkan frontend. No GBM, external memory or KMS.
#include <libretro_vulkan.h>
#include <pthread.h>
#include <assert.h>
static struct retro_hw_render_callback hw;
static struct retro_hw_render_interface_vulkan api;
static const struct retro_hw_render_context_negotiation_interface_vulkan *negotiation;
static struct retro_vulkan_image frame;
static VkBuffer target;
static VkDeviceMemory memory;
static VkCommandPool pool;
static VkCommandBuffer cmd;
static void *mapped;
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static void enter(void *p){(void)p;pthread_mutex_lock(&lock);}
static void leave(void *p){(void)p;pthread_mutex_unlock(&lock);}
static uint32_t index_zero(void *p){(void)p;return 0;}
static uint32_t index_mask(void *p){(void)p;return 1;}
static void require_vk(VkResult code) {
    if(code!=VK_SUCCESS){fprintf(stderr,"Vulkan call failed %d\n",code);exit(1);}
}
static void wait_queue(void *p) {
    enter(p);require_vk(vkQueueWaitIdle(api.queue));leave(p);
}
static void submit_image(void *p,const struct retro_vulkan_image *img,
                         uint32_t count,const VkSemaphore *sem,uint32_t family) {
    (void)p;(void)sem;(void)family;
    assert(!count && img);
    frame=*img;
}
static void init_vk(void) {
    assert(negotiation && negotiation->create_device);
    VkInstanceCreateInfo info={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo=negotiation->get_application_info()};
    VkInstance instance;
    require_vk(vkCreateInstance(&info,NULL,&instance));
    uint32_t count=1;
    VkPhysicalDevice gpu;
    require_vk(vkEnumeratePhysicalDevices(instance,&count,&gpu));assert(count==1);
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(gpu,&props);
    fprintf(stderr,"Vulkan probe: %s\n",props.deviceName);
    struct retro_vulkan_context ctx={0};
    if(!negotiation->create_device(&ctx,instance,gpu,VK_NULL_HANDLE,vkGetInstanceProcAddr,
                                   NULL,0,NULL,0,NULL))exit(1);
    api=(struct retro_hw_render_interface_vulkan){
        .interface_type=RETRO_HW_RENDER_INTERFACE_VULKAN,
        .interface_version=RETRO_HW_RENDER_INTERFACE_VULKAN_VERSION,
        .handle=&api,.instance=instance,.gpu=gpu,.device=ctx.device,.queue=ctx.queue,
        .queue_index=ctx.queue_family_index,.get_instance_proc_addr=vkGetInstanceProcAddr,
        .get_device_proc_addr=vkGetDeviceProcAddr,.get_sync_index=index_zero,
        .get_sync_index_mask=index_mask,.wait_sync_index=wait_queue,.set_image=submit_image,
        .lock_queue=enter,.unlock_queue=leave};
    VkBufferCreateInfo b={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size=400*480*4,.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    require_vk(vkCreateBuffer(ctx.device,&b,NULL,&target));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(ctx.device,target,&req);
    VkPhysicalDeviceMemoryProperties types;
    vkGetPhysicalDeviceMemoryProperties(gpu,&types);
    unsigned i,flags=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    for(i=0;i<types.memoryTypeCount;i++)if((req.memoryTypeBits&(1u<<i)) &&
        (types.memoryTypes[i].propertyFlags&flags)==flags)break;
    assert(i<types.memoryTypeCount);
    VkMemoryAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize=req.size,.memoryTypeIndex=i};
    require_vk(vkAllocateMemory(ctx.device,&alloc,NULL,&memory));
    require_vk(vkBindBufferMemory(ctx.device,target,memory,0));
    require_vk(vkMapMemory(ctx.device,memory,0,req.size,0,&mapped));
    VkCommandPoolCreateInfo pi={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex=ctx.queue_family_index,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT};
    require_vk(vkCreateCommandPool(ctx.device,&pi,NULL,&pool));
    VkCommandBufferAllocateInfo ci={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool=pool,.commandBufferCount=1};
    require_vk(vkAllocateCommandBuffers(ctx.device,&ci,&cmd));
}
static void *read_vk(void) {
    if(!frame.create_info.image)return NULL;
    enter(NULL);
    VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    require_vk(vkBeginCommandBuffer(cmd,&begin));
    VkImageMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask=VK_ACCESS_MEMORY_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT,
        .oldLayout=frame.image_layout,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
        .image=frame.create_info.image,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0,0,NULL,0,NULL,1,&b);
    VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={400,480,1}};
    vkCmdCopyImageToBuffer(cmd,b.image,b.newLayout,target,1,&copy);
    b.oldLayout=b.newLayout;b.newLayout=frame.image_layout;
    b.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;b.dstAccessMask=VK_ACCESS_MEMORY_READ_BIT;
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         0,0,NULL,0,NULL,1,&b);
    require_vk(vkEndCommandBuffer(cmd));
    VkSubmitInfo si={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
    require_vk(vkQueueSubmit(api.queue,1,&si,VK_NULL_HANDLE));
    require_vk(vkQueueWaitIdle(api.queue));
    leave(NULL);
    return mapped;
}
static void finish_vk(void) {
    require_vk(vkDeviceWaitIdle(api.device));
    vkDestroyCommandPool(api.device,pool,NULL);
    vkUnmapMemory(api.device,memory);
    vkDestroyBuffer(api.device,target,NULL);
    vkFreeMemory(api.device,memory,NULL);
    if(negotiation->destroy_device)negotiation->destroy_device();
    vkDestroyDevice(api.device,NULL);
    vkDestroyInstance(api.instance,NULL);
}
