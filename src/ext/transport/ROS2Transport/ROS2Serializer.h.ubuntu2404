// -*- C++ -*-
/*!
 * @file  ROS2Serializer.h
 * @brief ROS2 Serializer 
 * @date  $Date: 2019-02-04 03:08:03 $
 * @author Nobuhiko Miyamoto <n-miyamoto@aist.go.jp>
 *
 * Copyright (C) 2018
 *     Nobuhiko Miyamoto
 *     Robot Innovation Research Center,
 *     National Institute of
 *         Advanced Industrial Science and Technology (AIST), Japan
 *
 *     All rights reserved.
 *
 *
 */

#ifndef RTC_ROS2SERIALIZER_H
#define RTC_ROS2SERIALIZER_H

#include <rtm/ByteDataStreamBase.h>
#include <coil/Factory.h>
#include <rtm/Manager.h>

#if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__)
#pragma warning(push)
#pragma warning(disable:4819)
#endif
#if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__)
#pragma warning(pop)
#endif

#include <fastcdr/FastBuffer.h>
#include <fastcdr/Cdr.h>
#ifdef OPENRTM_ROS2_FASTDDS
#include <fastdds/rtps/common/SerializedPayload.hpp>
#else
#include <fastrtps/rtps/common/SerializedPayload.h>
#endif
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>

#if (STD_MSGS_VERSION_MAJOR >= 2)
#include <std_msgs/msg/detail/float32__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/float64__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/int16__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/int32__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/int64__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/int8__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/string__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/u_int16__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/u_int32__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/u_int64__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/u_int8__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/float32_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/float64_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/int16_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/int32_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/int64_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/int8_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/u_int16_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/u_int32_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/u_int64_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/u_int8_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/detail/string__rosidl_typesupport_fastrtps_cpp.hpp>
#include <geometry_msgs/msg/detail/point_stamped__rosidl_typesupport_fastrtps_cpp.hpp>
#include <geometry_msgs/msg/detail/quaternion_stamped__rosidl_typesupport_fastrtps_cpp.hpp>
#include <geometry_msgs/msg/detail/vector3_stamped__rosidl_typesupport_fastrtps_cpp.hpp>
#include <sensor_msgs/msg/detail/image__rosidl_typesupport_fastrtps_cpp.hpp>
#else
#include <std_msgs/msg/float32__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/float64__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/int16__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/int32__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/int64__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/int8__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/string__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/u_int16__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/u_int32__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/u_int64__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/u_int8__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/float32_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/float64_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/int16_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/int32_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/int64_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/int8_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/u_int16_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/u_int32_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/u_int64_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/u_int8_multi_array__rosidl_typesupport_fastrtps_cpp.hpp>
#include <std_msgs/msg/string__rosidl_typesupport_fastrtps_cpp.hpp>
#include <geometry_msgs/msg/point_stamped__rosidl_typesupport_fastrtps_cpp.hpp>
#include <geometry_msgs/msg/quaternion_stamped__rosidl_typesupport_fastrtps_cpp.hpp>
#include <geometry_msgs/msg/vector3_stamped__rosidl_typesupport_fastrtps_cpp.hpp>
#include <sensor_msgs/msg/image__rosidl_typesupport_fastrtps_cpp.hpp>
#endif

#include "ROS2MessageInfo.h"

namespace RTC
{
  /*!
   * @if jp
   *
   * @class ROS2SerializerBase
   *
   * @brief ROS2シリアライザ基底クラス
   *
   *
   * @since 2.0.0
   *
   * @else
   *
   * @class ROS2SerializerBase
   *
   * @brief 
   *
   *
   * @since 2.0.0
   *
   * @endif
   */
  template <class DataType>
  class ROS2SerializerBase : public ByteDataStream<DataType>
  {
  public:
    /*!
     * @if jp
     *
     * @brief コンストラクタ
     *
     * @else
     *
     * @brief Constructor
     *
     * @endif
     */
    ROS2SerializerBase() = default;

    /*!
     * @if jp
     *
     * @brief デストラクタ
     *
     * @else
     *
     * @brief Destructor
     *
     * @endif
     */
    ~ROS2SerializerBase() override;

    /*!
     * @if jp
     *
     * @brief 内部のバッファにデータを書き込む
     * 
     * @param buffer 書き込み元のバッファ
     * @param length データの長さ
     * 
     *
     * @else
     *
     * @brief 
     * 
     * @param buffer 
     * @param length 
     * 
     *
     * @endif
     */
    void writeData(const unsigned char* buffer, unsigned long length) override
    {
      if (length > UINT32_MAX)
      {
        throw std::length_error("Serialized payload too large");
      }

      if (length > m_message.max_size)
      {
        m_message.reserve(static_cast<uint32_t>(length));
      }

      if (length > 0)
      {
        if (buffer == nullptr)
        {
          throw std::invalid_argument("Null data buffer");
        }

        std::memcpy(m_message.data, buffer, length);
      }

      m_message.length = static_cast<uint32_t>(length);
    }

    /*!
     * @if jp
     *
     * @brief 内部のバッファからデータを読み込む
     * 
     * @param buffer 書き込み咲のバッファ
     * @param length データの長さ
     * 
     *
     * @else
     *
     * @brief 
     * 
     * @param buffer 
     * @param length 
     * 
     *
     * @endif
     */
    void readData(unsigned char* buffer, unsigned long length) const override
    {
      memcpy(buffer, m_message.data, length);
    }
    /*!
     * @if jp
     *
     * @brief データの長さ取得
     * 
     * @return データ長さ
     * 
     *
     * @else
     *
     * @brief 
     * 
     * @return
     * 
     *
     * @endif
     */
    unsigned long getDataLength() const override
    {
      return m_message.length;
    }
    /*!
     * @if jp
     *
     * @brief データの符号化
     * 
     * @param data 符号化前のデータ
     * @return true：符号化成功、false：失敗
     *
     * @else
     *
     * @brief 
     * 
     * @param data 
     * @return 
     *
     * @endif
     */
    bool serialize(const DataType& data) override
    {
      (void)data;
      return false;
    }
    /*!
     * @if jp
     *
     * @brief データの復号化
     * 
     * @param data 復号化後のデータを格納する変数
     * @return true：復号化成功、false：失敗
     *
     * @else
     *
     * @brief 
     * 
     * @param data 
     * @return 
     *
     * @endif
     */
    bool deserialize(DataType& data) override
    {
      (void)data;
      return false;
    }
    /*!
     * @if jp
     *
     * @brief std_msgsに属するデータを符号化する
     * 
     * @param msg 符号化前のデータ
     * @return true：符号化成功、false：失敗
     *
     * @else
     *
     * @brief 
     * 
     * @param msg 
     * @return 
     *
     * @endif
     */
    template <class MessageType>
    bool stdmsg_serialize(const MessageType& msg)
    {
      
      eprosima::fastcdr::FastBuffer fastbuffer;
      eprosima::fastcdr::Cdr ser(fastbuffer, eprosima::fastcdr::Cdr::DEFAULT_ENDIAN,
                eprosima::fastcdr::DDS_CDR);
      ser.serialize_encapsulation();

      std_msgs::msg::typesupport_fastrtps_cpp::cdr_serialize(msg, ser);

      return storeSerializedData(ser, fastbuffer);
    }
    /*!
     * @if jp
     *
     * @brief std_msgsに属するデータを復号化する
     * 
     * @param msg 復号化したデータを格納する変数
     * @return true：復号化成功、false：失敗
     *
     * @else
     *
     * @brief 
     * 
     * @param msg 
     * @return 
     *
     * @endif
     */
    template <class MessageType>
    bool stdmsg_deserialize(MessageType& msg)
    { 


      eprosima::fastcdr::FastBuffer fastbuffer((char*)m_message.data, m_message.length);
      eprosima::fastcdr::Cdr deser(fastbuffer, eprosima::fastcdr::Cdr::DEFAULT_ENDIAN,
                eprosima::fastcdr::DDS_CDR); // Object that deserializes the data.
      
      deser.read_encapsulation();
      
      m_message.encapsulation = deser.endianness() == eprosima::fastcdr::Cdr::BIG_ENDIANNESS ? CDR_BE : CDR_LE;

      std_msgs::msg::typesupport_fastrtps_cpp::cdr_deserialize(deser, msg);


      return true;
    }

    /*!
     * @if jp
     *
     * @brief geometry_msgsに属するデータを符号化する
     * 
     * @param msg 符号化前のデータ
     * @return true：符号化成功、false：失敗
     *
     * @else
     *
     * @brief 
     * 
     * @param msg 
     * @return 
     *
     * @endif
     */
    template <class MessageType>
    bool geometrymsg_serialize(const MessageType& msg)
    {
      
      eprosima::fastcdr::FastBuffer fastbuffer;
      eprosima::fastcdr::Cdr ser(fastbuffer, eprosima::fastcdr::Cdr::DEFAULT_ENDIAN,
                eprosima::fastcdr::DDS_CDR);
      ser.serialize_encapsulation();

      geometry_msgs::msg::typesupport_fastrtps_cpp::cdr_serialize(msg, ser);

      return storeSerializedData(ser, fastbuffer);
    }
    
    /*!
     * @if jp
     *
     * @brief geometry_msgsに属するデータを復号化する
     * 
     * @param msg 復号化したデータを格納する変数
     * @return true：復号化成功、false：失敗
     *
     * @else
     *
     * @brief 
     * 
     * @param msg 
     * @return 
     *
     * @endif
     */
    template <class MessageType>
    bool geometrymsg_deserialize(MessageType& msg)
    { 


      eprosima::fastcdr::FastBuffer fastbuffer((char*)m_message.data, m_message.length);
      eprosima::fastcdr::Cdr deser(fastbuffer, eprosima::fastcdr::Cdr::DEFAULT_ENDIAN,
                eprosima::fastcdr::DDS_CDR); // Object that deserializes the data.
      
      deser.read_encapsulation();
      
      m_message.encapsulation = deser.endianness() == eprosima::fastcdr::Cdr::BIG_ENDIANNESS ? CDR_BE : CDR_LE;

      geometry_msgs::msg::typesupport_fastrtps_cpp::cdr_deserialize(deser, msg);


      return true;
    }

    /*!
     * @if jp
     *
     * @brief sensor_msgsに属するデータを符号化する
     * 
     * @param msg 符号化前のデータ
     * @return true：符号化成功、false：失敗
     *
     * @else
     *
     * @brief 
     * 
     * @param msg 
     * @return 
     *
     * @endif
     */
    template <class MessageType>
    bool sensormsg_serialize(const MessageType& msg)
    {
      
      eprosima::fastcdr::FastBuffer fastbuffer;
      eprosima::fastcdr::Cdr ser(fastbuffer, eprosima::fastcdr::Cdr::DEFAULT_ENDIAN,
                eprosima::fastcdr::DDS_CDR);
      ser.serialize_encapsulation();

      sensor_msgs::msg::typesupport_fastrtps_cpp::cdr_serialize(msg, ser);

      return storeSerializedData(ser, fastbuffer);
    }
    
    /*!
     * @if jp
     *
     * @brief sensor_msgsに属するデータを復号化する
     * 
     * @param msg 復号化したデータを格納する変数
     * @return true：復号化成功、false：失敗
     *
     * @else
     *
     * @brief 
     * 
     * @param msg 
     * @return 
     *
     * @endif
     */
    template <class MessageType>
    bool sensormsg_deserialize(MessageType& msg)
    { 


      eprosima::fastcdr::FastBuffer fastbuffer((char*)m_message.data, m_message.length);
      eprosima::fastcdr::Cdr deser(fastbuffer, eprosima::fastcdr::Cdr::DEFAULT_ENDIAN,
                eprosima::fastcdr::DDS_CDR); // Object that deserializes the data.
      
      deser.read_encapsulation();
      
      m_message.encapsulation = deser.endianness() == eprosima::fastcdr::Cdr::BIG_ENDIANNESS ? CDR_BE : CDR_LE;

      sensor_msgs::msg::typesupport_fastrtps_cpp::cdr_deserialize(deser, msg);


      return true;
    }

  protected:
    /*!
     * @if jp
     *
     * @brief 符号化したデータを送信用のバッファへ格納する
     *
     * 符号化結果の長さに合わせて送信用のバッファを確保し、データを
     * コピーする。
     *
     * @param ser 符号化に使用したCdr
     * @param buffer 符号化したデータを保持するFastBuffer
     * @return true：格納成功、false：データが大きすぎる
     *
     * @else
     *
     * @brief Store serialized data in the payload buffer
     *
     * Reserve the payload buffer for the serialized length and copy
     * the data.
     *
     * @param ser Cdr used for serialization
     * @param buffer FastBuffer holding the serialized data
     * @return true: stored, false: the data is too large
     *
     * @endif
     */
    bool storeSerializedData(eprosima::fastcdr::Cdr& ser,
                             eprosima::fastcdr::FastBuffer& buffer)
    {
      const std::size_t length = ser.get_serialized_data_length();
      if (length > UINT32_MAX)
      {
        return false;
      }
      if (length > m_message.max_size)
      {
        m_message.reserve(static_cast<uint32_t>(length));
      }
      if (length > 0)
      {
        std::memcpy(m_message.data, buffer.getBuffer(), length);
      }
      m_message.length = static_cast<uint32_t>(length);
      m_message.encapsulation = ser.endianness() == eprosima::fastcdr::Cdr::BIG_ENDIANNESS ? CDR_BE : CDR_LE;
      return true;
    }

#ifdef OPENRTM_ROS2_FASTDDS
    eprosima::fastdds::rtps::SerializedPayload_t m_message;
#else
    eprosima::fastrtps::rtps::SerializedPayload_t m_message;
#endif
  };

  template <class DataType>
  ROS2SerializerBase<DataType>::~ROS2SerializerBase() = default;

  /*!
   * @if jp
   *
   * @class ROS2SimpleData
   *
   * @brief ROS2のFloat32、Int64等をRTMのTimedFloat、TimedLong等の単純なデータ型に変換するシリアライザ
   *
   *
   * @since 2.0.0
   *
   * @else
   *
   * @class ROS2SimpleData
   *
   * @brief 
   *
   *
   * @since 2.0.0
   *
   * @endif
   */
  template <class DataType, class MessageType, typename originalType, typename convertedType>
  class ROS2SimpleData : public ROS2SerializerBase<DataType>
  {
  public:
    /*!
     * @if jp
     *
     * @brief コンストラクタ
     *
     * @else
     *
     * @brief Constructor
     *
     * @endif
     */
    ROS2SimpleData() = default;
    /*!
     * @if jp
     *
     * @brief デストラクタ
     *
     * @else
     *
     * @brief Destructor
     *
     * @endif
     */
    ~ROS2SimpleData() override = default;

    /*!
     * @if jp
     *
     * @brief データの符号化
     * 
     * @param data 符号化前のデータ
     * @return true：符号化成功、false：失敗
     *
     * @else
     *
     * @brief 
     * 
     * @param data 
     * @return 
     *
     * @endif
     */
    bool serialize(const DataType& data) override
    {

      MessageType msg;
      msg.data = static_cast<convertedType>(data.data);
      
      return ROS2SerializerBase<DataType>::stdmsg_serialize(msg);

    }
    /*!
     * @if jp
     *
     * @brief データの復号化
     * 
     * @param data 復号化後のデータを格納する変数
     * @return true：復号化成功、false：失敗
     *
     * @else
     *
     * @brief 
     * 
     * @param data 
     * @return 
     *
     * @endif
     */
    bool deserialize(DataType& data) override
    { 

      MessageType msg;

      bool ret = ROS2SerializerBase<DataType>::stdmsg_deserialize(msg);

      data.data = static_cast<originalType>(msg.data);

      return ret;
    }
  };

  /*!
   * @if jp
   *
   * @class ROS2SequenceData
   *
   * @brief ROS2のFloat32MultiArray、Int64MultiArray等をRTMのTimedFloatSeq、TimedLongSeq等の配列データ型に変換するシリアライザ
   *
   *
   * @since 2.0.0
   *
   * @else
   *
   * @class ROS2SequenceData
   *
   * @brief 
   *
   *
   * @since 2.0.0
   *
   * @endif
   */
  template <class DataType, class MessageType, typename originalType, typename convertedType>
  class ROS2SequenceData : public ROS2SerializerBase<DataType>
  {
  public:
    /*!
     * @if jp
     *
     * @brief コンストラクタ
     *
     * @else
     *
     * @brief Constructor
     *
     * @endif
     */
    ROS2SequenceData() = default;
    /*!
     * @if jp
     *
     * @brief デストラクタ
     *
     * @else
     *
     * @brief Destructor
     *
     * @endif
     */
    ~ROS2SequenceData() override = default;

    /*!
     * @if jp
     *
     * @brief データの符号化
     * 
     * @param data 符号化前のデータ
     * @return true：符号化成功、false：失敗
     *
     * @else
     *
     * @brief 
     * 
     * @param data 
     * @return 
     *
     * @endif
     */
    bool serialize(const DataType& data) override
    {
      
      MessageType msg;
      
      for(CORBA::ULong i=0;i < data.data.length();i++)
      {
        msg.data.emplace_back(static_cast<convertedType>(data.data[i]));
      }
      
      
      return ROS2SerializerBase<DataType>::stdmsg_serialize(msg);
    }
    
    /*!
     * @if jp
     *
     * @brief データの復号化
     * 
     * @param data 復号化後のデータを格納する変数
     * @return true：復号化成功、false：失敗
     *
     * @else
     *
     * @brief 
     * 
     * @param data 
     * @return 
     *
     * @endif
     */
    bool deserialize(DataType& data) override
    { 

      MessageType msg;

      bool ret = ROS2SerializerBase<DataType>::stdmsg_deserialize(msg);

      data.data.length((CORBA::ULong)msg.data.size());
      int count = 0;
      for(auto & d : msg.data)
      {
        data.data[count] = static_cast<originalType>(d);
        count++;
      }

      return ret;
    }
  };

  /*!
   * @if jp
   *
   * @brief GlobalFactoryにROS2用シリアライザを追加する
   * 
   * @param marshalingtype シリアライザの名称
   *
   * @else
   *
   * @brief 
   *
   * @param marshalingtype 
   *
   * @endif
   */
  template <class DataType, class MessageType, class SerializerType>
  void addRos2Serializer(const std::string &marshalingtype)
  {
    addSerializer<DataType, SerializerType>(marshalingtype);

    ROS2DDSMessageInfoList::
            instance().addInfo(marshalingtype,
            new ROS2MessageInfo<MessageType>());
  }
}


extern "C"
{
  /*!
   * @if jp
   * @brief モジュール初期化関数
   *
   * ROS2シリアライザ のファクトリを登録する初期化関数。
   *
   * @else
   * @brief Module initialization
   *
   * 
   *
   * @endif
   */
  DLL_EXPORT void ROS2SerializerInit(RTC::Manager* manager);
}



#endif // RTC_ROSSERIALIZER_H

