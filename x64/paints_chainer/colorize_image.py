import sys
import os

import canvas as image
import cv2
import numpy as np
import chainer
import unet
from chainer import cuda, serializers, Variable

class Colorizer:
   def __init__(self):
      self.width = 0
      self.height = 0
      self.resize_target = 128

   def set_image_size(self):
      self.width = image.get_image_width(active_canvas)
      self.height = image.get_image_height(active_canvas)

   def load_model(self, path):
      self.cnn_128 = unet.UNET()
      self.cnn_512 = unet.UNET()
      serializers.load_npz(path + "/models/unet_128_standard", self.cnn_128)
      serializers.load_npz(path + "/models/unet_512_standard", self.cnn_512)

   def get_example(self, minimize=False, resize_target=128):
      image_gray_scale = np.zeros((self.height, self.width), np.float32)
      image.get_image_float_value_gray_scale(active_canvas, image_gray_scale)

      _image1 = image_gray_scale.copy()
      if minimize:
         if self.width < self.height:
            s0 = resize_target
            s1 = int(self.height * (resize_target / self.width))
            s1 = s1 - s1 % 16
            _s0 = 4 * s0
            _s1 = int(self.height * (_s0 / self.width))
            _s1 = (_s1+8) - (_s1+8) % 16
         else:
            s1 = resize_target
            s0 = int(self.width * (resize_target / self.height))
            s0 = s0 - s0 % 16
            _s1 = 4 * s1
            _s0 = int(self.width * (_s1 / self.height))
            _s0 = (_s0+8) - (_s0+8) % 16

         _image1 = image_gray_scale.copy()
         _image1 = cv2.resize(_image1, (_s1, _s0), interpolation=cv2.INTER_AREA)
         image_gray_scale = cv2.resize(image_gray_scale, (s1, s0), interpolation=cv2.INTER_AREA)

      image_reference = image_gray_scale[:, :, np.newaxis]
      image_gray_scale = _image1[:, :, np.newaxis]

      image_reference = np.insert(image_reference, 1, -512, axis=2)
      image_reference = np.insert(image_reference, 2, 128, axis=2)
      image_reference = np.insert(image_reference, 3, 128, axis=2)

      if minimize:
         image_ref = np.zeros((self.height, self.width, 4), np.uint8)
         image.get_image_pixels(active_canvas, image_ref)
         image_ref = cv2.resize(image_ref, (image_gray_scale.shape[1], image_gray_scale.shape[0]), interpolation=cv2.INTER_NEAREST)
         b, g, r, a = cv2.split(image_ref)
         image_ref = cv2.cvtColor(cv2.merge((b, g, r)), cv2.COLOR_RGB2YUV)

         for x in range(image_reference.shape[0]):
            for y in range(image_reference.shape[1]):
               if a[x][y] != 0:
                  for ch in range(3):
                     image_reference[x][y][ch + 1] = image_ref[x][y][ch]

      else:
         image_ref = np.zeros((self.width, self.height, 3), np.uint8)
         image.get_image_pixels(active_canvas, image_ref)
         image_ref = cv2.cvtColor(image_ref, cv2.COLOR_BGR2YUV)
         image_reference = cv2.resize(image_gray_scale, (image_ref.shape[1], image_ref.shape[0]), interpolation=cv2.INTER_AREA)
         image_ref = cv2.resize(image_ref, (image_gray_scale.shape[1], image_gray_scale.shape[0]), interpolation=cv2.INTER_AREA)

         image_reference[:, :, 1:] = image_ref

      return image_reference.transpose(2, 0, 1), image_gray_scale.transpose(2, 0, 1)

   def colorize(self):
      sample = self.get_example(minimize=True)
      sample_container = np.zeros(
         (1, 4, sample[0].shape[1], sample[0].shape[2]), dtype='f')
      sample_container[0, :] = sample[0]

      cnn = self.cnn_128

      with chainer.no_backprop_mode():
         with chainer.using_config('train', False):
            image_conv2d_layer = cnn.calc(Variable(sample_container))
      del sample_container

      input_bat = np.zeros((1, 4, sample[1].shape[1], sample[1].shape[2]), dtype='f')
      input_bat[0, 0, :] = sample[1]

      output = cuda.to_cpu(image_conv2d_layer.data[0])
      del image_conv2d_layer  # release memory

      for channel in range(3):
         input_bat[0, 1 + channel, :] = cv2.resize(output[channel, :], (sample[1].shape[2], sample[1].shape[1]), interpolation=cv2.INTER_CUBIC)

      link = input_bat
      with chainer.no_backprop_mode():
          with chainer.using_config('train', False):
              image_conv2d_layer = self.cnn_512.calc(Variable(link))
      del link

      temp_image = image_conv2d_layer.data[0].copy()
      temp_image = temp_image.transpose(2, 1, 0)
      temp_image = temp_image.clip(0, 255).astype(np.uint8)
      if self.width != temp_image.shape[1] or self.height != temp_image.shape[0]:
         temp_image = cv2.resize(temp_image, (self.height, self.width), interpolation=cv2.INTER_CUBIC)
      self.result = cv2.cvtColor(temp_image, cv2.COLOR_YUV2RGB)
      image.return_image_pixels(active_canvas, self.result)
      del image_conv2d_layer

   def print_image(self):
      print('width :', self.width, '   height :', self.height)
      print('image :', self.image_pixels)
